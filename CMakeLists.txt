cmake_minimum_required(VERSION 3.10)
project(AtomExchange)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Enable aggressive optimizations
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native -Wall -pthread")

include_directories(include)

add_executable(atom_exchange src/main.cpp)