//! The web side of the matchmaking: the rules are in `versus-rules`. One Durable Object holds the queue in its memory.
//! Two things are written: the players who have a profile (`register`), and who was refused for a day, as a sum of the
//! address, until the end of this day.

mod register;

use register::Register;
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::cell::RefCell;
use std::collections::HashMap;
use std::time::Duration;
use versus_rules::guard::{network, Ban, Guard, Verdict, PENALTY};
use versus_rules::players::Token;
use versus_rules::{clean_name, Queue, Refusal, Search, State as Answer, Ticket, Time};
use worker::{
    durable_object, event, Context, Date, Delay, DurableObject, Env, Error, Headers, Method,
    Request, RequestInit, Response, Result, State,
};

const LONGEST_BODY: usize = 1024;
/// An answer waits a little for an opponent: ES asks less often
const PATIENCE: Time = 20_000;
const BANNED: &str = "refused for 24 hours: too many requests";
const TICK: Duration = Duration::from_millis(500);

/// Written here from what Cloudflare says, never from what the player sends
const ADDRESS: &str = "x-versus-address";
/// Until when an address is refused, for the first part of the server only
const UNTIL: &str = "x-versus-until";

const BANS: &str = "bans";
const SALT: &str = "salt";
const MOST_BANS: usize = 5_000;

thread_local! {
    /// The refused addresses that came here: they do not reach the queue anymore
    static REFUSED: RefCell<HashMap<String, Time>> = RefCell::default();
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Asked {
    ticket: String,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Known {
    token: Token,
}

#[event(fetch)]
async fn fetch(req: Request, env: Env, _: Context) -> Result<Response> {
    let address = req.headers().get("cf-connecting-ip")?.unwrap_or_default();
    let home = network(&address);
    let is_refused = REFUSED.with_borrow_mut(|refused| {
        refused.retain(|_, until| *until > now());
        refused.contains_key(&home)
    });
    if is_refused {
        return refuse(BANNED, 403);
    }
    let known = matches!(
        (req.method(), req.path().as_str()),
        (Method::Get, "/v1/players")
            | (
                Method::Post,
                "/v1/search" | "/v1/wait" | "/v1/accept" | "/v1/leave" | "/v1/forget"
            )
    );
    if !known {
        return refuse("not found", 404);
    }
    let headers = Headers::new();
    headers.set(ADDRESS, &home)?;

    let url = req.url()?.to_string();
    let mut init = RequestInit::new();
    init.with_method(req.method()).with_headers(headers);
    init.with_body(body(req).await?.map(Into::into));
    let inner = Request::new_with_init(&url, &init)?;
    let queue = env.durable_object("QUEUE")?.get_by_name("queue")?;
    let answer = queue.fetch_with_request(inner).await?;
    let Some(until) = answer.headers().get(UNTIL)? else {
        return Ok(answer);
    };
    if let Ok(until) = until.parse() {
        REFUSED.with_borrow_mut(|refused| refused.insert(home, until));
    }
    refuse(BANNED, 403)
}

/// None for a GET. A body that is too long becomes an empty one, which is refused later.
async fn body(mut req: Request) -> Result<Option<String>> {
    if req.method() == Method::Get {
        return Ok(None);
    }
    let length = req.headers().get("content-length")?;
    let right = length
        .and_then(|length| length.parse().ok())
        .is_some_and(|length: usize| length <= LONGEST_BODY);
    Ok(Some(if right {
        req.text().await?
    } else {
        String::new()
    }))
}

fn refuse(why: &str, status: u16) -> Result<Response> {
    Ok(Response::from_json(&serde_json::json!({ "error": why }))?.with_status(status))
}

fn random<const N: usize>() -> Result<[u8; N]> {
    let mut bytes = [0; N];
    getrandom::fill(&mut bytes).map_err(|why| Error::RustError(why.to_string()))?;
    Ok(bytes)
}

fn write_ticket(ticket: Ticket) -> String {
    format!("{:032x}", u128::from_be_bytes(ticket))
}

fn read_ticket(body: &str) -> Option<Ticket> {
    let asked: Asked = serde_json::from_str(body).ok()?;
    let right = asked.ticket.len() == 32 && asked.ticket.bytes().all(|b| b.is_ascii_hexdigit());
    let number = u128::from_str_radix(&asked.ticket, 16).ok()?;
    right.then_some(number.to_be_bytes())
}

/// What was written before the server started again
struct Memory {
    salt: String,
    guard: Guard,
}

impl Memory {
    /// What is kept instead of an address
    fn key(&self, address: &str) -> String {
        let sum = Sha256::digest(format!("{}{address}", self.salt));
        sum[..16]
            .iter()
            .fold(String::new(), |key, byte| key + &format!("{byte:02x}"))
    }
}

#[durable_object]
pub struct Lobby {
    state: State,
    queue: RefCell<Queue>,
    memory: RefCell<Option<Memory>>,
    /// None when the table cannot be opened: the matches go on without it
    register: Option<Register>,
}

impl DurableObject for Lobby {
    fn new(state: State, _: Env) -> Self {
        Self {
            register: Register::open(state.storage().sql()).ok(),
            state,
            queue: RefCell::default(),
            memory: RefCell::default(),
        }
    }

    async fn fetch(&self, mut req: Request) -> Result<Response> {
        self.remember().await?;
        let address = req.headers().get(ADDRESS)?.unwrap_or_default();
        if let Some(refusal) = self.judge(&address, Guard::enter).await? {
            return Ok(refusal);
        }
        let path = req.path();
        let body = req.text().await?;
        let answer = self.answer(&path, &body, &address).await?;
        if answer.status_code() == 400 {
            if let Some(refusal) = self.judge(&address, Guard::wrong).await? {
                return Ok(refusal);
            }
        }
        Ok(answer)
    }

    /// Forgets who was refused, once the day is over
    async fn alarm(&self) -> Result<Response> {
        self.write_bans(None).await?;
        Response::empty()
    }
}

impl Lobby {
    async fn remember(&self) -> Result<()> {
        if self.memory.borrow().is_some() {
            return Ok(());
        }
        let storage = self.state.storage();
        let salt: Option<String> = storage.get(SALT).await?;
        let salt = match salt {
            Some(salt) => salt,
            None => {
                let salt = write_ticket(random()?);
                storage.put(SALT, &salt).await?;
                salt
            }
        };
        let bans: Vec<Ban> = storage.get(BANS).await?.unwrap_or_default();
        let mut guard = Guard::default();
        guard.restore(bans, now());
        // another request may have done it meanwhile
        self.memory
            .borrow_mut()
            .get_or_insert(Memory { salt, guard });
        Ok(())
    }

    /// None when the request can go on
    async fn judge(
        &self,
        address: &str,
        count: impl FnOnce(&mut Guard, &str, Time) -> Verdict,
    ) -> Result<Option<Response>> {
        let (key, verdict) = {
            let mut memory = self.memory.borrow_mut();
            let Some(memory) = memory.as_mut() else {
                return Err(Error::RustError("not ready".into()));
            };
            let key = memory.key(address);
            let verdict = count(&mut memory.guard, &key, now());
            (key, verdict)
        };
        match verdict {
            Verdict::Welcome => Ok(None),
            Verdict::TooFast => refuse("too fast", 429).map(Some),
            Verdict::Banned { until, is_new } => {
                if is_new {
                    self.write_bans(Some(Ban { key, until })).await?;
                }
                let answer = refuse(BANNED, 403)?;
                answer.headers().set(UNTIL, &until.to_string())?;
                Ok(Some(answer))
            }
        }
    }

    async fn write_bans(&self, new: Option<Ban>) -> Result<()> {
        let storage = self.state.storage();
        let mut bans: Vec<Ban> = storage.get(BANS).await?.unwrap_or_default();
        bans.retain(|ban| ban.until > now());
        bans.extend(new);
        let excess = bans.len().saturating_sub(MOST_BANS);
        bans.drain(..excess);
        let Some(first) = bans.first() else {
            storage.delete(BANS).await?;
            return Ok(());
        };
        let wait = first.until.saturating_sub(now()).min(PENALTY) + 1000;
        storage.set_alarm(Duration::from_millis(wait)).await?;
        storage.put(BANS, &bans).await
    }

    async fn answer(&self, path: &str, body: &str, address: &str) -> Result<Response> {
        if path == "/v1/players" {
            let counts = self.queue.borrow().counts(now());
            return Response::from_json(&counts);
        }
        if path == "/v1/search" {
            return self.search(body, address);
        }
        if path == "/v1/forget" {
            return self.forget(body);
        }
        let Some(ticket) = read_ticket(body) else {
            return refuse("wrong request", 400);
        };
        if path == "/v1/leave" {
            self.queue.borrow_mut().leave(&ticket);
            return Response::from_json(&serde_json::json!({}));
        }
        self.wait(&ticket, path == "/v1/accept").await
    }

    fn search(&self, body: &str, address: &str) -> Result<Response> {
        let Ok(search) = serde_json::from_str::<Search>(body) else {
            return refuse("wrong request", 400);
        };
        let ticket: Ticket = random()?;
        let player = search.player.clone();
        let name = clean_name(&search.name);
        let entered = self
            .queue
            .borrow_mut()
            .enter(ticket, search, address.to_owned(), now());
        match entered {
            Ok(()) => {
                let home = self.memory.borrow().as_ref().map(|m| m.key(address));
                if let (Some(player), Some(register), Some(home)) = (player, &self.register, home) {
                    // a player can look for a match even when nothing can be written
                    let _ = register.visit(&player, &name, &home, now());
                }
                Response::from_json(&serde_json::json!({ "ticket": write_ticket(ticket) }))
            }
            Err(Refusal::Wrong) => refuse("wrong request", 400),
            Err(Refusal::TooMany) => refuse("too many searches from this address", 429),
            Err(Refusal::Full) => refuse("too many players", 503),
        }
    }

    fn forget(&self, body: &str) -> Result<Response> {
        let Ok(Known { token }) = serde_json::from_str(body) else {
            return refuse("wrong request", 400);
        };
        match &self.register {
            Some(register) => {
                register.forget(&token)?;
                Response::from_json(&serde_json::json!({}))
            }
            None => refuse("not ready", 503),
        }
    }

    /// Until there is an opponent, or until this opponent has accepted too
    async fn wait(&self, ticket: &Ticket, is_accepted: bool) -> Result<Response> {
        let end = now() + PATIENCE;
        loop {
            let seed = random()?;
            let answer = if is_accepted {
                self.queue.borrow_mut().accept(ticket, now())
            } else {
                self.queue.borrow_mut().ask(ticket, seed, now())
            };
            if answer != Answer::Waiting || now() >= end {
                return Response::from_json(&answer);
            }
            Delay::from(TICK).await;
        }
    }
}

fn now() -> Time {
    Date::now().as_millis()
}
