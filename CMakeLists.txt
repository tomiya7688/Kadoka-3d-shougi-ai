# 三次元将棋（9x9x9）C++20 コアのビルド定義です。
# ライブラリ kadoka_shogi3d と、engine3d/tests/*_test.cpp ごとのテスト実行ファイルを作ります。

cmake_minimum_required(VERSION 3.20)

project(Kadoka3DShougi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ライブラリのソースと公開ヘッダの場所です。
file(GLOB SHOGI3D_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/src/*.cpp)

add_library(kadoka_shogi3d ${SHOGI3D_SOURCES})
target_include_directories(kadoka_shogi3d PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/include)

enable_testing()

# テストは *_test.cpp を1つずつ実行ファイルにし、ctest に登録します。
# 後から追加したテストも CONFIGURE_DEPENDS により再構成時に自動で拾われます。
file(GLOB SHOGI3D_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/tests/*_test.cpp)

foreach(test_source IN LISTS SHOGI3D_TEST_SOURCES)
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name} ${test_source})
    target_link_libraries(${test_name} PRIVATE kadoka_shogi3d)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# MinGW では、PATH を絞った子として自分自身を起動するテストが実行時 DLL を見つけられるよう、静的リンクにします。
if(MINGW)
    target_link_options(ai_adapter_sandbox_memory_test PRIVATE -static)
endif()

# 深さ 2 の perft は Release の時だけビルドします。実行時間が長いため ctest には登録せず、CI の Release ジョブが直接実行します。
# ファイル名は *_test.cpp にしないため、上の glob には拾われません。
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_executable(perft_depth2_release ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/tests/perft_depth2_release.cpp)
    target_link_libraries(perft_depth2_release PRIVATE kadoka_shogi3d)

    # 学習 Pipeline の最小版（自己対局 → リーグ → 要約）も Release の時だけビルドします。
    # 実行は手動（taskset -c 0 pipeline <局数> <seed> <手数上限> <出力先>）で行い、ctest には登録しません。
    add_executable(pipeline ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/tools/pipeline_main.cpp)
    target_link_libraries(pipeline PRIVATE kadoka_shogi3d)
endif()

# 1行1コマンドの対話型 CLI（doc/roadmap/CLI_3D.md）は、Release と Debug の両方でビルドします。
# 実行は手動（cli_main）で行い、ctest には登録しません。
add_executable(cli_main ${CMAKE_CURRENT_SOURCE_DIR}/engine3d/tools/cli_main.cpp)
target_link_libraries(cli_main PRIVATE kadoka_shogi3d)
