cmake_minimum_required(VERSION 3.20)
project(GameClient VERSION 1.0 LANGUAGES CXX)

# C++17 là đủ
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# VCPKG toolchain nếu dùng vcpkg
# set(CMAKE_TOOLCHAIN_FILE "C:/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

# Find packages
find_package(SDL2 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Boost REQUIRED COMPONENTS system)

# Add executable
add_executable(GameClient
    main.cpp
)

# Link thư viện
target_link_libraries(GameClient PRIVATE
    SDL2::SDL2
    SDL2::SDL2main
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
)
# --- INCLUDE DIRECTORIES (nếu cần) ---
# target_include_directories(my_drogon_app PRIVATE ${SDL2_INCLUDE_DIRS})
# target_include_directories(my_drogon_app PRIVATE ${Drogon_INCLUDE_DIRS})

# --- COMPILE DEFINITIONS (nếu cần) ---
# target_compile_definitions(my_drogon_app PRIVATE SOMETHING=1)