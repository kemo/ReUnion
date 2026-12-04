# Unit tests, fuzz targets and the packet benchmark. They link the plugin sources with a fake engine
# (fake_engine.cpp) instead of ReHLDS. Run them with ./test-linux.sh, ./fuzz-linux.sh and ./bench-linux.sh.
cmake_minimum_required(VERSION 3.10)
project(reunion_tests CXX)

option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FUZZ "Build the libFuzzer targets with the sanitizers (needs clang)" OFF)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SRC "${ROOT}/reunion/src")

set(PLUGIN_SRCS
	${SRC}/client_auth.cpp ${SRC}/dllapi.cpp ${SRC}/engine_api.cpp ${SRC}/h_export.cpp ${SRC}/meta_api.cpp
	${SRC}/murmur3.cpp ${SRC}/query_banlist.cpp ${SRC}/query_bugfix.cpp ${SRC}/query_limiter.cpp
	${SRC}/reunion_api.cpp ${SRC}/reunion_authorizers.cpp ${SRC}/reunion_cfg.cpp ${SRC}/reunion_player.cpp
	${SRC}/reunion_rehlds_api.cpp ${SRC}/reunion_utils.cpp ${SRC}/Rijndael.cpp ${SRC}/RijndaelChanged.cpp
	${SRC}/sdk_util.cpp ${SRC}/server_info.cpp ${SRC}/sha2.cpp ${SRC}/Sizebuf.cpp
)

if (CMAKE_SYSTEM_PROCESSOR MATCHES "86|amd64|AMD64")
	list(APPEND PLUGIN_SRCS ${SRC}/public_amalgamation.cpp)
	# no PIC, like the plugin (reunion/CMakeLists.txt): the benchmark counts the same code
	set(ARCH_FLAGS -msse3 -fno-pie)
	set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
	add_link_options(-no-pie)
else()
	# The SDK headers include x86 intrinsics headers; nothing in the plugin uses them.
	# char is signed on x86: revHash and the ids depend on it.
	list(APPEND PLUGIN_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/nonx86/sys_stubs.cpp)
	set(ARCH_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/nonx86)
	set(ARCH_FLAGS -fsigned-char)
endif()

add_custom_target(appversion COMMAND "${ROOT}/reunion/version/appversion.sh" "${ROOT}")

add_library(plugin STATIC ${PLUGIN_SRCS})
add_dependencies(plugin appversion)

target_include_directories(plugin PUBLIC
	${ARCH_INCLUDES}
	${ROOT}/reunion ${SRC} ${ROOT}/reunion/version
	${ROOT}/dep/rehlsdk/common ${ROOT}/dep/rehlsdk/dlls ${ROOT}/dep/rehlsdk/engine
	${ROOT}/dep/rehlsdk/pm_shared ${ROOT}/dep/rehlsdk/public ${ROOT}/dep/metamod
	${CMAKE_CURRENT_SOURCE_DIR}
)

# The defines and code generation flags of reunion/CMakeLists.txt
target_compile_definitions(plugin PUBLIC
	linux LINUX _LINUX __linux__ NDEBUG _GLIBCXX_USE_CXX11_ABI=0
	_stricmp=strcasecmp _strnicmp=strncasecmp _snprintf=snprintf
)
target_compile_options(plugin PUBLIC
	${ARCH_FLAGS} -U_FORTIFY_SOURCE -fno-exceptions -fno-builtin -fno-rtti -fno-sized-deallocation
	-Wno-unknown-pragmas -Wno-write-strings -Wno-strict-aliasing
)

# Any sanitizer report stops the run. No alignment check: the plugin reads packet structs through casts,
# and x86 allows unaligned loads.
if (SANITIZE OR FUZZ)
	target_compile_options(plugin PUBLIC -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=all)
	target_link_options(plugin PUBLIC -fsanitize=address,undefined)
else()
	target_compile_options(plugin PUBLIC -O3 -g -fno-stack-protector)
endif()

add_library(fake STATIC fake_engine.cpp tickets.cpp)
target_link_libraries(fake PUBLIC plugin dl)

set(FUZZ_TARGETS fuzz_connect fuzz_query fuzz_config)

if (FUZZ)
	target_compile_options(plugin PUBLIC -fsanitize=fuzzer-no-link)
	foreach(target ${FUZZ_TARGETS})
		add_executable(${target} fuzz/${target}.cpp)
		target_link_libraries(${target} fake)
		target_link_options(${target} PRIVATE -fsanitize=fuzzer)
	endforeach()
else()
	add_executable(reunion_tests test_main.cpp test_ids.cpp test_gamerz.cpp test_query.cpp test_config.cpp
		test_tickets.cpp test_logging.cpp)
	target_link_libraries(reunion_tests fake)

	# replay_<target> FILE...: runs a fuzz input without libFuzzer, for example a crash on i386
	foreach(target ${FUZZ_TARGETS})
		add_executable(replay_${target} fuzz/${target}.cpp fuzz/replay_main.cpp)
		target_link_libraries(replay_${target} fake)
	endforeach()
	add_executable(fuzz_seeds fuzz/fuzz_seeds.cpp)
	target_link_libraries(fuzz_seeds fake)

	add_executable(bench_packets bench/bench_packets.cpp)
	target_link_libraries(bench_packets fake)
endif()
