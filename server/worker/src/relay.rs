//! Passes the packets of a match from one player to the other, so that neither learns the address of the other. One
//! Durable Object for each room; it has two places. The lobby says who can enter, and is paid in advance.

use crate::{now, refuse, ADDRESS};
use serde::Deserialize;
use std::cell::{Cell, RefCell};
use std::time::Duration;
use versus_rules::budget::{Payer, SLICE};
use versus_rules::players::Token;
use versus_rules::tunnel::Pace;
use worker::{
    durable_object, DurableObject, Env, Error, Headers, Method, Request, RequestInit, Response,
    Result, State, WebSocket, WebSocketIncomingMessage, WebSocketPair,
};

/// Only between the parts of the server: `fetch` does not let anybody else ask it
pub const PAY: &str = "/inside/pay";
/// What the lobby says of the player, for the room
const PAYER: &str = "x-versus-payer";
/// The token of who has a profile. Not in the address, that is written in many places.
const TOKEN: &str = "x-versus-token";
const SIDE: &str = "x-versus-side";
const SIDES: [&str; 2] = ["host", "join"];

/// Asks for the next slice before the last one is over
const EARLY: i64 = 1_000;
/// A room without any match does not stay open
const IDLE: Duration = Duration::from_secs(10 * 60);

const REPLACED: u16 = 4000;
const NO_BUDGET: u16 = 4001;
const TOO_MUCH: u16 = 4002;
const NOBODY: u16 = 4003;

/// What the player asks for
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Entrance {
    pub room: String,
    pub side: String,
    pub token: Option<Token>,
}

impl Entrance {
    pub fn is_right(&self) -> bool {
        versus_rules::tunnel::is_room(&self.room) && SIDES.contains(&&*self.side)
    }
}

fn inside(path: &str, body: String, address: &str) -> Result<Request> {
    let headers = Headers::new();
    headers.set(ADDRESS, address)?;
    let mut init = RequestInit::new();
    init.with_method(Method::Post)
        .with_headers(headers)
        .with_body(Some(body.into()));
    Request::new_with_init(&format!("https://lobby{path}"), &init)
}

/// Opens the room for a player, or gives the refusal of the lobby
pub async fn enter(req: &Request, env: &Env, address: &str) -> Result<Response> {
    if req.headers().get("upgrade")?.as_deref() != Some("websocket") {
        return refuse("a WebSocket is needed", 426);
    }
    let url = req.url()?;
    let of = |name| {
        let mut pairs = url.query_pairs();
        let found = pairs.find(|(key, _)| key == name);
        found.map(|(_, value)| value.into_owned())
    };
    let (room, side) = (
        of("room").unwrap_or_default(),
        of("side").unwrap_or_default(),
    );
    let token = req.headers().get(TOKEN)?;
    let entrance = serde_json::json!({ "room": room, "side": side, "token": token });
    let lobby = env.durable_object("QUEUE")?.get_by_name("queue")?;
    let asked = inside("/v1/relay", entrance.to_string(), address)?;
    let mut answer = lobby.fetch_with_request(asked).await?;
    if answer.status_code() != 200 {
        return Ok(answer);
    }
    let payer: Payer = answer.json().await?;

    let headers = Headers::new();
    headers.set("upgrade", "websocket")?;
    headers.set(PAYER, &serde_json::to_string(&payer)?)?;
    headers.set(SIDE, &side)?;
    let mut init = RequestInit::new();
    init.with_headers(headers);
    let place = env.durable_object("RELAY")?.get_by_name(&room)?;
    place
        .fetch_with_request(Request::new_with_init("https://relay/", &init)?)
        .await
}

#[durable_object]
pub struct Relay {
    state: State,
    env: Env,
    /// How many messages are still paid. Forgotten when nobody plays for ten seconds: the next slice is then paid early.
    paid: Cell<i64>,
    is_paying: Cell<bool>,
    paces: RefCell<[Pace; 2]>,
}

impl DurableObject for Relay {
    fn new(state: State, env: Env) -> Self {
        Self {
            state,
            env,
            paid: Cell::default(),
            is_paying: Cell::default(),
            paces: RefCell::default(),
        }
    }

    async fn fetch(&self, req: Request) -> Result<Response> {
        let of = |name| Ok::<_, Error>(req.headers().get(name)?.unwrap_or_default());
        let (side, payer) = (of(SIDE)?, of(PAYER)?);
        let payer: Payer = serde_json::from_str(&payer)?;
        // a player whose connection was lost comes back before the server knows it
        for old in self.state.get_websockets_with_tag(&side) {
            close(&old, REPLACED, "replaced");
        }
        let WebSocketPair { client, server } = WebSocketPair::new()?;
        self.state.accept_websocket_with_tags(&server, &[&side]);
        server.serialize_attachment(&payer)?;
        self.state.storage().set_alarm(IDLE).await?;
        if let Some(other) = self.other(&side) {
            for player in [&server, &other] {
                // the match can start
                drop(player.send_with_str("both"));
            }
        }
        Response::from_websocket(client)
    }

    async fn websocket_message(
        &self,
        from: WebSocket,
        message: WebSocketIncomingMessage,
    ) -> Result<()> {
        let Some(side) = self.state.get_tags(&from).pop() else {
            return Ok(());
        };
        let WebSocketIncomingMessage::Binary(bytes) = message else {
            close(&from, TOO_MUCH, "wrong message");
            return Ok(());
        };
        let place = usize::from(side != SIDES[0]);
        if !self.paces.borrow_mut()[place].count(bytes.len(), now()) {
            close(&from, TOO_MUCH, "too many messages");
            return Ok(());
        }
        // the packets first: the match does not wait for the payment
        if let Some(other) = self.other(&side) {
            drop(other.send_with_bytes(&bytes));
        }
        self.paid.set(self.paid.get() - 1);
        if self.paid.get() < EARLY && !self.is_paying.replace(true) {
            let is_paid = self.pay().await;
            self.is_paying.set(false);
            if !is_paid.unwrap_or(false) {
                self.close_all(NO_BUDGET, "no more matches today");
            }
        }
        Ok(())
    }

    async fn websocket_close(&self, ws: WebSocket, _: usize, _: String, _: bool) -> Result<()> {
        self.left(&ws);
        Ok(())
    }

    async fn websocket_error(&self, ws: WebSocket, _: Error) -> Result<()> {
        self.left(&ws);
        Ok(())
    }

    /// Somebody who waits alone does not wait forever
    async fn alarm(&self) -> Result<Response> {
        if SIDES.iter().all(|side| self.other(side).is_some()) {
            self.state.storage().set_alarm(IDLE).await?;
        } else {
            self.close_all(NOBODY, "nobody came");
        }
        Response::empty()
    }
}

impl Relay {
    /// The one who is on the other side, if they are still there
    fn other(&self, side: &str) -> Option<WebSocket> {
        let other = SIDES[usize::from(side == SIDES[0])];
        let players = self.state.get_websockets_with_tag(other);
        players.into_iter().rfind(is_open)
    }

    async fn pay(&self) -> Result<bool> {
        let mut payers: Vec<Payer> = Vec::new();
        for player in self.state.get_websockets().iter().filter(|ws| is_open(ws)) {
            payers.extend(player.deserialize_attachment::<Payer>()?);
        }
        let lobby = self.env.durable_object("QUEUE")?.get_by_name("queue")?;
        let asked = inside(PAY, serde_json::to_string(&payers)?, "")?;
        let is_paid = lobby.fetch_with_request(asked).await?.status_code() == 200;
        if is_paid {
            self.paid.set(self.paid.get() + i64::from(SLICE));
        }
        Ok(is_paid)
    }

    fn left(&self, ws: &WebSocket) {
        let side = self.state.get_tags(ws).pop().unwrap_or_default();
        // who was replaced did not leave
        let mut same = self.state.get_websockets_with_tag(&side).into_iter();
        if same.any(|other| is_open(&other)) {
            return;
        }
        if let Some(other) = self.other(&side) {
            drop(other.send_with_str("alone"));
        }
        close(ws, 1000, "");
    }

    fn close_all(&self, code: u16, why: &str) {
        for player in self.state.get_websockets() {
            close(&player, code, why);
        }
    }
}

fn is_open(ws: &WebSocket) -> bool {
    ws.as_ref().ready_state() == 1
}

/// Nothing to do when it is closed already
fn close(ws: &WebSocket, code: u16, why: &str) {
    drop(ws.close(Some(code), Some(why)));
}
