

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <iostream>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <string>
#include <boost/beast.hpp>
#include <boost/asio.hpp>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using tcp = boost::asio::ip::tcp;
namespace websocket = boost::beast::websocket;

// --- PLAYER STATE ---
struct PlayerState {
    float x = 100.0f;
    float y = 100.0f;
};

// --- GLOBAL STATE ---
std::unordered_map<std::string, PlayerState> players;
std::mutex mtx;

// --- INPUT STATE ---
json current_input = { {"up", false}, {"down", false}, {"left", false}, {"right", false} };
std::mutex input_mtx;

// --- WEBSOCKET THREAD ---
void ws_thread(const std::string& host, const std::string& port) {
    while (true) {
        try {
            boost::asio::io_context ioc;
            tcp::resolver resolver(ioc);
            websocket::stream<tcp::socket> ws(ioc);

            auto const results = resolver.resolve(host, port);
            boost::asio::connect(ws.next_layer(), results);
            ws.handshake(host, "/ws/");
            std::cout << "Connected to server\n";

            while (true) {
                // --- SEND INPUT ---
                {
                    std::lock_guard<std::mutex> lock(input_mtx);
                    ws.write(boost::asio::buffer(current_input.dump()));
                }

                // --- READ GAME STATE ---
                boost::beast::flat_buffer buffer;
                ws.read(buffer);
                auto msg = boost::beast::buffers_to_string(buffer.data());
                json j = json::parse(msg);

                {
                    std::lock_guard<std::mutex> lock(mtx);
                    for (auto& [id, val] : j.items()) {
                        players[id].x = val["x"];
                        players[id].y = val["y"];
                    }
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(16)); // 60FPS
            }

        } catch (std::exception& e) {
            std::cerr << "WebSocket error: " << e.what() << " | reconnect in 2s...\n";
            std::this_thread::sleep_for(std::chrono::seconds(2));
            // **Không xóa players**, giữ nhân vật
        }
    }
}

// --- MAIN ---
int main() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cout << "SDL_Init Error: " << SDL_GetError() << std::endl;
        return 1;
    }

    SDL_Window* win = SDL_CreateWindow("Game Client", 100, 100, 640, 480, SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);

    // Start WebSocket thread
    std::thread t(ws_thread, "127.0.0.1", "8080");
    t.detach();

    bool running = true;
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                bool pressed = (e.type == SDL_KEYDOWN);
                std::lock_guard<std::mutex> lock(input_mtx);
                switch(e.key.keysym.sym) {
                    case SDLK_w: current_input["up"] = pressed; break;
                    case SDLK_s: current_input["down"] = pressed; break;
                    case SDLK_a: current_input["left"] = pressed; break;
                    case SDLK_d: current_input["right"] = pressed; break;
                }
            }
        }

        // --- RENDER ---
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);

        SDL_SetRenderDrawColor(ren, 255, 0, 0, 255);
        {
            std::lock_guard<std::mutex> lock(mtx);
            for (auto& [id, player] : players) {
                SDL_Rect r = { (int)player.x, (int)player.y, 50, 50 };
                SDL_RenderFillRect(ren, &r);
            }
        }

        SDL_RenderPresent(ren);
        SDL_Delay(16); // ~60 FPS
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}


// #define SDL_MAIN_HANDLED
// #include <SDL.h>
// #include <iostream>
// #include <thread>
// #include <string>
// #include <mutex>
// #include <unordered_map>
// #include <boost/beast.hpp>
// #include <boost/asio.hpp>
// #include <nlohmann/json.hpp>

// using json = nlohmann::json;
// using tcp = boost::asio::ip::tcp;
// namespace websocket = boost::beast::websocket;

// // --- PLAYER STATE ---
// struct PlayerState {
//     float x = 100.0f;
//     float y = 100.0f;
// };

// // --- GLOBAL ---
// std::unordered_map<std::string, PlayerState> players;
// std::mutex mtx;

// // --- WEBSOCKET THREAD ---
// void ws_thread() {
//     try {
//         boost::asio::io_context ioc;
//         tcp::resolver resolver(ioc);
//         websocket::stream<tcp::socket> ws(ioc);

//         auto const results = resolver.resolve("127.0.0.1", "8080");
//         boost::asio::connect(ws.next_layer(), results);

//         ws.handshake("127.0.0.1", "/ws/");

//         for(;;) {
//             boost::beast::flat_buffer buffer;
//             ws.read(buffer);
//             auto msg = boost::beast::buffers_to_string(buffer.data());
//             json j = json::parse(msg);

//             std::lock_guard<std::mutex> lock(mtx);
//             players.clear();
//             for (auto& [id, val] : j.items()) {
//                 players[id] = { val["x"], val["y"] };
//             }
//         }
//     } catch (std::exception& e) {
//         std::cerr << "WebSocket error: " << e.what() << std::endl;
//     }
// }

// // --- SEND INPUT ---
// void send_input(websocket::stream<tcp::socket>& ws, const json& input) {
//     ws.write(boost::asio::buffer(input.dump()));
// }

// // --- MAIN ---
// int main() {
//     if (SDL_Init(SDL_INIT_VIDEO) != 0) {
//         std::cout << "SDL_Init Error: " << SDL_GetError() << std::endl;
//         return 1;
//     }

//     SDL_Window* win = SDL_CreateWindow("Game", 100, 100, 640, 480, SDL_WINDOW_SHOWN);
//     SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);

//     std::thread t(ws_thread);
//     t.detach();

//     bool running = true;
//     SDL_Event e;

//     while (running) {
//         while (SDL_PollEvent(&e)) {
//             if (e.type == SDL_QUIT) running = false;
//         }

//         // --- RENDER ---
//         SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
//         SDL_RenderClear(ren);

//         SDL_SetRenderDrawColor(ren, 255, 0, 0, 255);
//         {
//             std::lock_guard<std::mutex> lock(mtx);
//             for (auto& [id, player] : players) {
//                 SDL_Rect r = { (int)player.x, (int)player.y, 50, 50 };
//                 SDL_RenderFillRect(ren, &r);
//             }
//         }

//         SDL_RenderPresent(ren);
//         SDL_Delay(16); // ~60 FPS
//     }

//     SDL_DestroyRenderer(ren);
//     SDL_DestroyWindow(win);
//     SDL_Quit();
//     return 0;
// }