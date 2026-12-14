cmake_minimum_required(VERSION 3.22)

project(
    pqc_blockchain_lab
    VERSION 0.1.0
    DESCRIPTION "Educational C++ blockchain with post-quantum signatures"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenSSL 3.0 REQUIRED)
find_package(secp256k1 CONFIG REQUIRED)

add_library(pqc_core
    src/block.cpp
    src/block_header.cpp
    src/blockchain.cpp
    src/chain_params.cpp
    src/crypto/sha256.cpp
    src/difficulty.cpp
    src/genesis.cpp
    src/merkle.cpp
    src/pow.cpp
    src/random.cpp
    src/secp256k1_scheme.cpp
    src/serialization.cpp
    src/signature.cpp
    src/subsidy.cpp
    src/transaction.cpp
    src/transaction_auth.cpp
    src/utxo.cpp
    src/wallet.cpp
)
add_library(pqc::core ALIAS pqc_core)

target_include_directories(pqc_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(pqc_core
    PUBLIC
        OpenSSL::Crypto
        secp256k1::secp256k1
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pqc_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_executable(pqc_node
    apps/node/main.cpp
)

target_link_libraries(pqc_node
    PRIVATE
        pqc::core
)

include(CTest)

if(BUILD_TESTING)
    include(FetchContent)

    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
        GIT_SHALLOW TRUE
    )

    FetchContent_MakeAvailable(googletest)

add_executable(pqc_tests
    tests/unit/block_header_test.cpp
    tests/unit/block_test.cpp
    tests/unit/blockchain_test.cpp
    tests/unit/chain_params_test.cpp
    tests/unit/difficulty_test.cpp
    tests/unit/genesis_test.cpp
    tests/unit/merkle_test.cpp
    tests/unit/pow_test.cpp
    tests/unit/serialization_test.cpp
    tests/unit/sha256_test.cpp
    tests/unit/signature_test.cpp
    tests/unit/subsidy_test.cpp
    tests/unit/transaction_auth_test.cpp
    tests/unit/transaction_test.cpp
    tests/unit/utxo_test.cpp
    tests/unit/wallet_test.cpp
)

    target_link_libraries(pqc_tests
        PRIVATE
            pqc::core
            GTest::gtest_main
    )

    include(GoogleTest)
    gtest_discover_tests(pqc_tests)
endif()
