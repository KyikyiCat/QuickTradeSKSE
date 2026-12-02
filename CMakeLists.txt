cmake_minimum_required(VERSION 3.21)

project(QuickTrade VERSION 1.1.0.0 LANGUAGES CXX)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(Git REQUIRED)

set(COMMONLIBSSE_COMMIT "0048f7342416deabaa547771aa743948f993ec9a")
set(COMMONLIBSSE_DIR "${CMAKE_BINARY_DIR}/_deps/CommonLibSSE")

if(NOT EXISTS "${COMMONLIBSSE_DIR}/CMakeLists.txt")
	execute_process(
		COMMAND "${GIT_EXECUTABLE}" clone --branch v17.0.0 --depth 1 --recurse-submodules --shallow-submodules
			https://github.com/alandtse/CommonLibSSE-NG "${COMMONLIBSSE_DIR}"
		RESULT_VARIABLE COMMONLIB_CLONE_RESULT
	)
	if(NOT COMMONLIB_CLONE_RESULT EQUAL 0)
		message(FATAL_ERROR "Failed to clone CommonLibSSE-NG v17.0.0")
	endif()
endif()

execute_process(
	COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
	WORKING_DIRECTORY "${COMMONLIBSSE_DIR}"
	OUTPUT_VARIABLE COMMONLIBSSE_HEAD
	OUTPUT_STRIP_TRAILING_WHITESPACE
	RESULT_VARIABLE COMMONLIB_HEAD_RESULT
)
if(NOT COMMONLIB_HEAD_RESULT EQUAL 0 OR NOT COMMONLIBSSE_HEAD STREQUAL COMMONLIBSSE_COMMIT)
	message(FATAL_ERROR "CommonLibSSE-NG must be pinned to ${COMMONLIBSSE_COMMIT}; found ${COMMONLIBSSE_HEAD}")
endif()

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR ON CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)

add_subdirectory("${COMMONLIBSSE_DIR}" CommonLibSSE)

set(PLUGIN_SOURCES
	src/Decision.h
	src/InputSupport.h
	src/QuickBarter.cpp
	src/QuickBarter.h
	src/Settings.cpp
	src/Settings.h
	src/main.cpp
	src/pch.h
)

add_library(${PROJECT_NAME} SHARED ${PLUGIN_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE)

if(MSVC)
	target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX /permissive- /EHsc /utf-8)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
	PREFIX ""
	OUTPUT_NAME "QuickTrade"
)

include(CTest)
if(BUILD_TESTING)
	add_executable(QuickTradeTests tests/DecisionTests.cpp src/Decision.h src/InputSupport.h)
	target_include_directories(QuickTradeTests PRIVATE src)
	target_compile_features(QuickTradeTests PRIVATE cxx_std_23)
	if(MSVC)
		target_compile_options(QuickTradeTests PRIVATE /W4 /WX /permissive- /EHsc /utf-8)
	endif()
	add_test(NAME QuickTrade.Decision COMMAND QuickTradeTests)
endif()
