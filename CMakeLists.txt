# Builds Armagetron Advanced for the browser: the client, or with
# -DDEDICATED=ON the server that a hosting player's page runs in a Worker.
cmake_minimum_required(VERSION 3.24)
project(armagetron-web C CXX)
option(DEDICATED "Build the dedicated server" OFF)
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Configure with emcmake (see pixi.toml)")
endif()
set(CMAKE_CXX_STANDARD 17)
# Error messages quote source paths; keep them relative to this repo.
add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")
set(SRC ${CMAKE_SOURCE_DIR}/engine/src)

# libxml2 reads the arena maps. Only the parser and reader are needed.
include(FetchContent)
foreach(opt ICONV LZMA ZLIB PYTHON PROGRAMS TESTS THREADS HTTP FTP CATALOG DEBUG HTML LEGACY MODULES DOCBOOK
            C14N ISO8859X REGEXPS RELAXNG SCHEMAS SCHEMATRON XINCLUDE XPATH XPTR WRITER)
  set(LIBXML2_WITH_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libxml2
  URL https://download.gnome.org/sources/libxml2/2.13/libxml2-2.13.9.tar.xz
  URL_HASH SHA256=a2c9ae7b770da34860050c309f903221c67830c86e4a7e760692b803df95143a EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(libxml2)

file(GLOB GAME CONFIGURE_DEPENDS ${SRC}/tools/*.cpp ${SRC}/network/*.cpp ${SRC}/engine/*.cpp ${SRC}/render/*.cpp
     ${SRC}/ui/*.cpp ${SRC}/tron/*.cpp ${SRC}/thirdparty/particles/*.cpp)
# Test programs and tools that aren't part of the game.
list(FILTER GAME EXCLUDE REGEX "/(memtest|tSafePTRBase|transfab|l2_demo|l3_demo|astat|master|nettest|nettest_main|test|testgl|rConsoleCout)\\.cpp$")

add_executable(armagetron ${GAME} port/net_web.cpp)
if(DEDICATED)
  target_compile_definitions(armagetron PRIVATE DEDICATED)
  set(NAME armagetron-server)
  list(FILTER GAME EXCLUDE REGEX "thirdparty")
  target_link_options(armagetron PRIVATE -sENVIRONMENT=worker,node -sEXPORTED_RUNTIME_METHODS=FS,callMain -sEXPORT_NAME=createArmagetronServer)
else()
  set(NAME armagetron)
  target_sources(armagetron PRIVATE port/sdl_web.cpp port/gl1.cpp)
  set(PORTS --use-port=libpng --use-port=libjpeg)
  target_compile_options(armagetron PRIVATE ${PORTS})
  target_link_options(armagetron PRIVATE ${PORTS} -lidbfs.js -sEXPORTED_RUNTIME_METHODS=FS,callMain,IDBFS,ENV -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sENVIRONMENT=web -sEXPORT_NAME=createArmagetron)
endif()
set_target_properties(armagetron PROPERTIES OUTPUT_NAME ${NAME})

target_compile_options(armagetron PRIVATE -fexceptions -Wno-macro-redefined -Wno-deprecated-declarations
  "SHELL:-iquote ${CMAKE_SOURCE_DIR}/port" "SHELL:-iquote ${SRC}"
  "SHELL:-iquote ${SRC}/tools" "SHELL:-iquote ${SRC}/network" "SHELL:-iquote ${SRC}/render" "SHELL:-iquote ${SRC}/ui"
  "SHELL:-iquote ${SRC}/engine" "SHELL:-iquote ${SRC}/tron" "SHELL:-iquote ${SRC}/thirdparty/particles")
target_include_directories(armagetron PRIVATE port/include)
target_link_libraries(armagetron PRIVATE LibXml2)
# The game's menus and rounds are nested loops that wait in the middle, so
# Asyncify lets them hand control back to the browser.
target_link_options(armagetron PRIVATE -fexceptions -sASYNCIFY -sASYNCIFY_STACK_SIZE=262144 -sSTACK_SIZE=2MB
  -sMODULARIZE -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=64MB -sFORCE_FILESYSTEM -sINVOKE_RUN=0 -sEXIT_RUNTIME=0
  -sEXPORTED_FUNCTIONS=_main,_malloc,_free)
