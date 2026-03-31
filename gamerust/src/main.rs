

use actix::*;
use actix_web::{web, App, HttpServer, HttpRequest, HttpResponse};
use actix_web_actors::ws;
use serde::{Serialize, Deserialize};
use std::collections::HashMap;
use uuid::Uuid;

#[derive(Serialize, Deserialize, Clone)]
struct PlayerState { id: String, x: f32, y: f32 }

#[derive(Serialize, Deserialize)]
struct InputMessage { up: bool, down: bool, left: bool, right: bool }

#[derive(Message)]
#[rtype(result="()")]
struct Connect { id: String, addr: Addr<WsSession> }

#[derive(Message)]
#[rtype(result="()")]
struct Disconnect { id: String }

#[derive(Message)]
#[rtype(result="()")]
struct PlayerInput { id: String, input: InputMessage }

#[derive(Message)]
#[rtype(result="()")]
struct BroadcastState { state: String }

struct GameServer { sessions: HashMap<String, Addr<WsSession>>, players: HashMap<String, PlayerState> }

impl GameServer { fn new() -> Self { Self { sessions: HashMap::new(), players: HashMap::new() } }

fn broadcast_state(&self) {
    let state_json = serde_json::to_string(&self.players).unwrap();
    for session in self.sessions.values() {
        session.do_send(BroadcastState { state: state_json.clone() });
    }
}}

impl Actor for GameServer { type Context = Context<Self>; }

impl Handler<Connect> for GameServer {
    type Result = ();
    fn handle(&mut self, msg: Connect, _: &mut Context<Self>) {
        self.sessions.insert(msg.id.clone(), msg.addr);
        self.players.insert(msg.id.clone(), PlayerState { id: msg.id.clone(), x: 100.0, y: 100.0 });
        self.broadcast_state();
    }
}

impl Handler<Disconnect> for GameServer {
    type Result = ();
    fn handle(&mut self, msg: Disconnect, _: &mut Context<Self>) {
        self.sessions.remove(&msg.id);
        self.players.remove(&msg.id);
        self.broadcast_state();
    }
}

impl Handler<PlayerInput> for GameServer {
    type Result = ();
    fn handle(&mut self, msg: PlayerInput, _: &mut Context<Self>) {
        if let Some(player) = self.players.get_mut(&msg.id) {
            let speed = 5.0;
            if msg.input.up { player.y -= speed; }
            if msg.input.down { player.y += speed; }
            if msg.input.left { player.x -= speed; }
            if msg.input.right { player.x += speed; }
        }
        self.broadcast_state();
    }
}

// --- WEBSOCKET SESSION ---
struct WsSession { id: String, server: Addr<GameServer> }

impl Actor for WsSession { type Context = ws::WebsocketContext<Self>;
    fn started(&mut self, ctx: &mut Self::Context) { self.server.do_send(Connect { id: self.id.clone(), addr: ctx.address() }); }
    fn stopped(&mut self, _: &mut Self::Context) { self.server.do_send(Disconnect { id: self.id.clone() }); }
}

impl StreamHandler<Result<ws::Message, ws::ProtocolError>> for WsSession {
    fn handle(&mut self, msg: Result<ws::Message, ws::ProtocolError>, _: &mut Self::Context) {
        if let Ok(ws::Message::Text(text)) = msg {
            if let Ok(input) = serde_json::from_str::<InputMessage>(&text) {
                self.server.do_send(PlayerInput { id: self.id.clone(), input });
            }
        }
    }
}

impl Handler<BroadcastState> for WsSession {
    type Result = ();
    fn handle(&mut self, msg: BroadcastState, ctx: &mut ws::WebsocketContext<Self>) { ctx.text(msg.state); }
}

// --- ROUTES ---
async fn ws_route(req: HttpRequest, stream: web::Payload, srv: web::Data<Addr<GameServer>>) -> HttpResponse {
    let id = Uuid::new_v4().to_string();
    let session = WsSession { id, server: srv.get_ref().clone() };
    ws::start(session, &req, stream).unwrap()
}

async fn index() -> HttpResponse {
    let html = r#"
    <!DOCTYPE html>
    <html>
    <head><title>Game Control</title></head>
    <body>
        <h1>Control the Game</h1>
        <button onclick='send("up")'>Up</button>
        <button onclick='send("down")'>Down</button>
        <button onclick='send("left")'>Left</button>
        <button onclick='send("right")'>Right</button>
        <script>
        let ws = new WebSocket("ws://127.0.0.1:8080/ws/");
        function send(dir){
            let input = {up:false,down:false,left:false,right:false};
            if(dir==="up") input.up=true;
            if(dir==="down") input.down=true;
            if(dir==="left") input.left=true;
            if(dir==="right") input.right=true;
            ws.send(JSON.stringify(input));
        }
        ws.onmessage = e => console.log("Game State:", e.data);
        </script>
    </body>
    </html>
    "#;
    HttpResponse::Ok().content_type("text/html").body(html)
}

#[actix_web::main]
async fn main() -> std::io::Result<()> {
    let server = GameServer::new().start();

    HttpServer::new(move || {
        App::new()
            .app_data(web::Data::new(server.clone()))
            .route("/", web::get().to(index))
            .route("/ws/", web::get().to(ws_route))
    })
    .bind(("127.0.0.1", 8080))?
    .run()
    .await
}