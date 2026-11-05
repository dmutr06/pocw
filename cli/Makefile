CXX      ?= c++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -O2 -pthread -MMD -MP \
            -Isrc -I../vendor -I../vendor/asio/include -DASIO_STANDALONE

APP_OBJS  := build/obj/args.o
MAIN_OBJ  := build/obj/main.o
TEST_OBJS := build/obj-tests/main.o build/obj-tests/args_test.o

.PHONY: build test clean

build: build/search

test: build/tests
	./build/tests

clean:
	rm -rf build

build/search: $(MAIN_OBJ) $(APP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/tests: $(TEST_OBJS) $(APP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

build/obj-tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

-include $(wildcard build/obj/*.d build/obj-tests/*.d)
