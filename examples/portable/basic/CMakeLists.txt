cmake_minimum_required(VERSION 3.16)
project(PortablePhyOwner LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11) # The library target supplies the required C++17.
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_subdirectory("../../.." dp8382x)
find_package(Threads REQUIRED)
add_executable(portable_phy_owner main.cpp SimulatedMdio.cpp)
target_link_libraries(portable_phy_owner PRIVATE DP8382x Threads::Threads)

enable_testing()
add_test(NAME portable_two_instance_owner COMMAND portable_phy_owner)
set_tests_properties(portable_two_instance_owner PROPERTIES TIMEOUT 10)
