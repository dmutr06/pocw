CXX      ?= c++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -O2 -pthread -MMD -MP \
            -Isrc -I../vendor -I../vendor/asio/include -DASIO_STANDALONE

APP_OBJS  := build/obj/src/main.o build/obj/src/routes.o build/obj/src/wire_format.o build/obj/src/ws_pipeline.o build/obj/src/search_socket.o build/obj/src/api.o build/obj/src/query_expander.o build/obj/src/ollama_client.o build/obj/src/cached_probe.o build/obj/src/health.o \
             build/obj/src/search_service.o build/obj/src/index.o \
             build/obj/src/ranking.o build/obj/src/tokenizer.o \
             build/obj/src/thread_pool.o build/obj/src/directory_document_source.o
TEST_OBJS := build/obj/tests/main.o build/obj/tests/health_test.o \
             build/obj/tests/tokenizer_test.o build/obj/tests/thread_pool_test.o \
             build/obj/tests/index_test.o build/obj/tests/ranking_test.o \
             build/obj/tests/search_service_test.o build/obj/tests/document_source_test.o \
             build/obj/tests/api_test.o build/obj/tests/routes_test.o \
             build/obj/tests/query_expander_test.o build/obj/tests/cached_probe_test.o \
             build/obj/tests/ollama_client_test.o \
             build/obj/tests/ws_pipeline_test.o build/obj/tests/search_socket_test.o \
             build/obj/tests/hash_table_test.o build/obj/tests/concurrent_map_test.o \
             build/obj/src/routes.o build/obj/src/wire_format.o build/obj/src/ws_pipeline.o \
             build/obj/src/search_socket.o build/obj/src/query_expander.o \
             build/obj/src/ollama_client.o build/obj/src/cached_probe.o \
             build/obj/src/health.o build/obj/src/tokenizer.o \
             build/obj/src/thread_pool.o build/obj/src/index.o \
             build/obj/src/ranking.o build/obj/src/search_service.o \
             build/obj/src/directory_document_source.o build/obj/src/api.o

.PHONY: build test clean format lint

SOURCES := $(shell find src tests -name '*.cpp' -o -name '*.h')
CLANG_FORMAT ?= $(or $(shell command -v clang-format),$(shell xcrun --find clang-format 2>/dev/null))

build: build/server

test: build/tests
	./build/tests

format:
	$(CLANG_FORMAT) -i $(SOURCES)

lint:
	$(CLANG_FORMAT) --dry-run --Werror $(SOURCES)

clean:
	rm -rf build

build/server: $(APP_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/tests: $(TEST_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

-include $(APP_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
