CMAKE_FLAGS :=
ifeq ($(OS),Windows_NT)
else
	UNAME_S := $(shell uname -s)
	ifeq ($(UNAME_S),Darwin)
		CMAKE_FLAGS += -DCMAKE_PREFIX_PATH="$(shell brew --prefix)"
	endif
endif

.PHONY: build debug reldebug release clean test

debug:
	cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug $(CMAKE_FLAGS)
	cmake --build build/debug

reldebug:
	cmake -S . -B build/reldebug -DCMAKE_BUILD_TYPE=RelWithDebInfo $(CMAKE_FLAGS)
	cmake --build build/reldebug

release:
	cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release $(CMAKE_FLAGS)
	cmake --build build/release

clean:
	-make -C build/release clean
	-make -C build/debug clean
	-make -C build/reldebug clean

test:
	cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON $(CMAKE_FLAGS)
	cmake --build build/debug --target cmd_recognizer_tests move_resolver_tests collision_tests ringbuffer_tests
	ctest --test-dir build/debug --output-on-failure $(CTEST_FLAGS)

all: debug reldebug release

fmt:
	find src -name '*.cpp' -o -name '*.hpp' | xargs clang-format --style=file -i
