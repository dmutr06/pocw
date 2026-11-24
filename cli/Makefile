CXX      ?= c++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -O2 -pthread -MMD -MP \
            -Isrc -I../vendor -I../vendor/asio/include -DASIO_STANDALONE \
            -DCPPHTTPLIB_USE_NON_BLOCKING_GETADDRINFO

ifeq ($(shell uname -s),Darwin)
LDLIBS += -framework CoreFoundation -framework CFNetwork
else ifeq ($(shell uname -s),Linux)
LDLIBS += -lanl
endif

APP_OBJS  := build/obj/args.o build/obj/client.o
MAIN_OBJ  := build/obj/main.o
TEST_OBJS := build/obj-tests/main.o build/obj-tests/args_test.o build/obj-tests/client_test.o

.PHONY: build test clean format lint

SOURCES := $(shell find src tests -name '*.cpp' -o -name '*.h')
CLANG_FORMAT ?= $(or $(shell command -v clang-format),$(shell xcrun --find clang-format 2>/dev/null))

build: search

test: build/tests search
	./build/tests
	python3 tests/smoke_test.py

format:
	$(CLANG_FORMAT) -i $(SOURCES)

lint:
	$(CLANG_FORMAT) --dry-run --Werror $(SOURCES)

clean:
	rm -f search
	rm -rf build

search: build/search
	ln -sf build/search $@

build/search: $(MAIN_OBJ) $(APP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDLIBS)

build/tests: $(TEST_OBJS) $(APP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDLIBS)

build/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

build/obj-tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

-include $(wildcard build/obj/*.d build/obj-tests/*.d)
