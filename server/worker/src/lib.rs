//! The web side of the matchmaking: the rules are in `versus-rules`. One Durable Object holds the queue in its memory.
//! `relay` passes the packets of the matches whose emulator has no relay of its own.
//!
//! Four things are written: the players who have a profile (`register`), their rankings (`ladder`), what the relay used today,
//! and who was refused for a day, as a sum of the address, until the end of this day.

mod ladder;
mod register;
mod relay;

use ladder::Ladder;
use register::Register;
use relay::Entrance;
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::cell::RefCell;
use std::collections::{BTreeMap, HashMap};
use std::time::Duration;
use versus_rules::budget::{Budget, Payer, Spent, KNOWN};
use versus_rules::guard::{network, Ban, Guard, Verdict, PENALTY};
use versus_rules::players::Token;
use versus_rules::session::{Decision, News, Sessions, Standing};
use versus_rules::{clean_name, is_word, Queue, Refusal, Search, State as Answer, Ticket, Time};
use worker::{
    durable_object, event, Context, Date, Delay, DurableObject, Env, Error, Headers, Method,
    Request, RequestInit, Response, Result, State,
};

const LONGEST_BODY: usize = 1024;
/// An answer waits a little for an opponent: ES asks less often
const PATIENCE: Time = 20_000;
const BANNED: &str = "refused for 24 hours: too many requests";
/// The host empties the memory after 10 seconds without any work, but the players think before they accept, and ES only
/// gives its news every 20 seconds. Longer than `session::SILENCE`, so that who disappears is judged.
/// <https://developers.cloudflare.com/durable-objects/concepts/durable-object-lifecycle/>
const AWAKE: Duration = Duration::from_secs(75);
const TICK: Duration = Duration::from_millis(500);

/// Written here from what Cloudflare says, never from what the player sends
const ADDRESS: &str = "x-versus-address";
/// Until when an address is refused, for the first part of the server only
const UNTIL: &str = "x-versus-until";

/// Those of the web page: `resources/versus/`, without the co-op ones
const GAMES: [&str; 9] = [
    "sfiii3", "ssf2t", "sfa3", "kof98", "kof2002", "mvsc", "umk3", "cvs2", "mvsc2",
];
/// The web page never makes the queue work more than once in this time, whatever the number of visitors
const BOARD_LIFE: Time = 30_000;

const BANS: &str = "bans";
const SALT: &str = "salt";
const RELAY: &str = "relay";
const MOST_BANS: usize = 5_000;

thread_local! {
    /// The refused addresses that came here: they do not reach the queue anymore
    static REFUSED: RefCell<HashMap<String, Time>> = RefCell::default();
    /// The last answer to the web page, and when it was read
    static BOARD: RefCell<Option<(Time, String)>> = RefCell::default();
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

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Replaced {
    token: Token,
    new: Token,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Ranked {
    game: String,
    token: Option<Token>,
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
        (Method::Get, "/v1/players" | "/v1/board" | "/v1/relay")
            | (
                Method::Post,
                "/v1/search"
                    | "/v1/wait"
                    | "/v1/accept"
                    | "/v1/leave"
                    | "/v1/forget"
                    | "/v1/replace"
                    | "/v1/news"
                    | "/v1/ranking"
            )
    );
    if !known {
        return refuse("not found", 404);
    }
    let is_board = req.path() == "/v1/board";
    if is_board {
        let board = BOARD.with_borrow(|board| {
            let fresh = board.as_ref().filter(|(when, _)| now() < when + BOARD_LIFE);
            fresh.map(|(_, text)| text.clone())
        });
        if let Some(board) = board {
            return json(board);
        }
    }
    if req.path() == "/v1/relay" {
        return check(relay::enter(&req, &env, &home).await?, home);
    }
    let headers = Headers::new();
    headers.set(ADDRESS, &home)?;

    let url = req.url()?.to_string();
    let mut init = RequestInit::new();
    init.with_method(req.method()).with_headers(headers);
    init.with_body(body(req).await?.map(Into::into));
    let inner = Request::new_with_init(&url, &init)?;
    let queue = env.durable_object("QUEUE")?.get_by_name("queue")?;
    let mut answer = queue.fetch_with_request(inner).await?;
    if is_board && answer.status_code() == 200 {
        let board = answer.text().await?;
        BOARD.set(Some((now(), board.clone())));
        return json(board);
    }
    check(answer, home)
}

/// Remembers who was just refused for a day
fn check(answer: Response, home: String) -> Result<Response> {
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

fn json(text: String) -> Result<Response> {
    let answer = Response::ok(text)?;
    answer.headers().set("content-type", "application/json")?;
    Ok(answer)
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

fn read_ticket(text: &str) -> Option<Ticket> {
    let right = text.len() == 32 && text.bytes().all(|b| b.is_ascii_hexdigit());
    let number = u128::from_str_radix(text, 16).ok()?;
    right.then_some(number.to_be_bytes())
}

/// What was written before the server started again
struct Memory {
    salt: String,
    guard: Guard,
    budget: Budget,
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
    sessions: RefCell<Sessions>,
    memory: RefCell<Option<Memory>>,
    /// None when the table cannot be opened: the matches go on without it
    register: Option<Register>,
    ladder: Option<Ladder>,
}

impl DurableObject for Lobby {
    fn new(state: State, _: Env) -> Self {
        Self {
            register: Register::open(state.storage().sql()).ok(),
            ladder: Ladder::open(state.storage().sql()).ok(),
            state,
            queue: RefCell::default(),
            sessions: RefCell::default(),
            memory: RefCell::default(),
        }
    }

    async fn fetch(&self, mut req: Request) -> Result<Response> {
        self.remember().await?;
        let address = req.headers().get(ADDRESS)?.unwrap_or_default();
        if req.path() == relay::PAY {
            return self.pay(&req.text().await?).await;
        }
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
        let spent: Spent = storage.get(RELAY).await?.unwrap_or_default();
        let budget = Budget::restore(spent);
        let mut guard = Guard::default();
        guard.restore(bans, now());
        // another request may have done it meanwhile
        self.memory.borrow_mut().get_or_insert(Memory {
            salt,
            guard,
            budget,
        });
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
        if path == "/v1/board" {
            return self.board();
        }
        if path == "/v1/search" {
            return self.search(body, address);
        }
        if path == "/v1/forget" {
            return self.forget(body);
        }
        if path == "/v1/replace" {
            return self.replace(body);
        }
        if path == "/v1/news" {
            return self.news(body).await;
        }
        if path == "/v1/relay" {
            return self.welcome(body, address);
        }
        if path == "/v1/ranking" {
            return self.ranking(body);
        }
        let asked = serde_json::from_str::<Asked>(body).ok();
        let Some(ticket) = asked.and_then(|asked| read_ticket(&asked.ticket)) else {
            return refuse("wrong request", 400);
        };
        if path == "/v1/leave" {
            self.queue.borrow_mut().leave(&ticket);
            return Response::from_json(&serde_json::json!({}));
        }
        self.wait(&ticket, path == "/v1/accept").await
    }

    /// Can this player use the relay today?
    fn welcome(&self, body: &str, address: &str) -> Result<Response> {
        let entrance = serde_json::from_str::<Entrance>(body).ok();
        let Some(entrance) = entrance.filter(Entrance::is_right) else {
            return refuse("wrong request", 400);
        };
        // who cannot be read is a guest: they can still play
        let known = entrance.token.and_then(|token| self.matches(&token).ok());
        let mut memory = self.memory.borrow_mut();
        let Some(memory) = memory.as_mut() else {
            return refuse("not ready", 503);
        };
        let payer = Payer {
            home: memory.key(address),
            known: known.is_some_and(|matches| matches >= KNOWN),
        };
        if memory.budget.is_open(&payer, now()) {
            Response::from_json(&payer)
        } else {
            refuse("no more matches today", 503)
        }
    }

    /// How many ranked matches this player has
    fn matches(&self, token: &Token) -> Result<u32> {
        let (Some(register), Some(ladder)) = (&self.register, &self.ladder) else {
            return Ok(0);
        };
        register
            .code(token)?
            .map_or(Ok(0), |code| ladder.matches(&code))
    }

    /// Another slice for the match of these players
    async fn pay(&self, payers: &str) -> Result<Response> {
        let payers: Vec<Payer> = serde_json::from_str(payers)?;
        let spent = {
            let mut memory = self.memory.borrow_mut();
            let budget = memory.as_mut().map(|memory| &mut memory.budget);
            budget.and_then(|budget| budget.pay(&payers, now()).then(|| budget.spent()))
        };
        let Some(spent) = spent else {
            return refuse("no more matches today", 503);
        };
        self.state.storage().put(RELAY, &spent).await?;
        Response::ok("")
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
                    if !register
                        .visit(&player, &name, &home, now())
                        .unwrap_or(false)
                    {
                        self.queue.borrow_mut().unrank(&ticket);
                    }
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
                if let (Some(code), Some(ladder)) = (register.code(&token)?, &self.ladder) {
                    ladder.forget(&code)?;
                }
                register.forget(&token)?;
                Response::from_json(&serde_json::json!({}))
            }
            None => refuse("not ready", 503),
        }
    }

    /// The key of the player was stolen: everything goes to another one, and the old one is worth nothing
    fn replace(&self, body: &str) -> Result<Response> {
        let Ok(Replaced { token, new }) = serde_json::from_str(body) else {
            return refuse("wrong request", 400);
        };
        let (Some(register), Some(ladder)) = (&self.register, &self.ladder) else {
            return refuse("not ready", 503);
        };
        if let Some([old, new]) = register.replace(&token, &new, now())? {
            ladder.rename(&old, &new)?;
            self.queue.borrow_mut().rename(&old, &new);
            self.sessions.borrow_mut().rename(&old, &new);
        }
        Response::from_json(&serde_json::json!({}))
    }

    /// What a player saw of their match. When they left, waits until nothing can change anymore: the other one may have
    /// disappeared, and this is only known after some time.
    async fn news(&self, body: &str) -> Result<Response> {
        let news = serde_json::from_str::<News>(body).ok();
        let read = news.and_then(|news| Some((read_ticket(&news.ticket)?, news)));
        let Some((ticket, news)) = read else {
            return refuse("wrong request", 400);
        };
        let heard = self.sessions.borrow_mut().hear(&ticket, &news, now());
        let Some(decisions) = heard else {
            return refuse("wrong request", 400);
        };
        self.write(&decisions);
        self.stay_awake();
        let end = now() + PATIENCE;
        loop {
            let standing = self.sessions.borrow_mut().standing(&ticket);
            let changes = news.left && matches!(standing, Standing::Open(_));
            if !changes || now() >= end {
                return Response::from_json(&standing);
            }
            Delay::from(TICK).await;
            let decisions = self.sessions.borrow_mut().check(&ticket, now());
            self.write(&decisions);
        }
    }

    fn write(&self, decisions: &[Decision]) {
        let Some(ladder) = &self.ladder else {
            return;
        };
        for Decision { pair, verdict } in decisions {
            // when it cannot be written, the match does not count
            if let Ok(Some(gains)) = ladder.write(pair, *verdict, now()) {
                self.sessions.borrow_mut().credit(pair, gains);
            }
        }
    }

    fn ranking(&self, body: &str) -> Result<Response> {
        let asked = serde_json::from_str::<Ranked>(body).ok();
        let Some(Ranked { game, token }) = asked.filter(|asked| is_word(&asked.game, 32)) else {
            return refuse("wrong request", 400);
        };
        let (Some(register), Some(ladder)) = (&self.register, &self.ladder) else {
            return refuse("not ready", 503);
        };
        let own = match token {
            Some(token) => register.code(&token)?,
            None => None,
        };
        Response::from_json(&ladder.ranking(&game, own.as_deref(), now())?)
    }

    /// Everything that the web page shows
    fn board(&self) -> Result<Response> {
        let Some(ladder) = &self.ladder else {
            return refuse("not ready", 503);
        };
        let mut games = BTreeMap::new();
        for game in GAMES {
            games.insert(game, ladder.best(game, now())?);
        }
        let waiting = self.queue.borrow().counts(now());
        Response::from_json(&serde_json::json!({ "games": games, "waiting": waiting }))
    }

    /// Keeps the memory for a while after the answer
    fn stay_awake(&self) {
        self.state.wait_until(Delay::from(AWAKE));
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
            if answer == Answer::Ready {
                if let Some(pair) = self.queue.borrow().pair(ticket) {
                    self.sessions.borrow_mut().open(pair, now());
                }
            }
            if answer != Answer::Waiting || now() >= end {
                self.stay_awake();
                return Response::from_json(&answer);
            }
            Delay::from(TICK).await;
        }
    }
}

fn now() -> Time {
    Date::now().as_millis()
}
