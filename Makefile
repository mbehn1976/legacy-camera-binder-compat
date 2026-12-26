# SPDX-License-Identifier: Apache-2.0
CXX ?= g++
FLAGS = -std=c++14 -Wall -Wextra -Wpedantic -Werror -Itests/host_stubs

.PHONY: test ubsan clean
test:
	mkdir -p build
	$(CXX) $(FLAGS) tests/host_protocol_model.cpp -o build/host-model
	./build/host-model
ubsan:
	mkdir -p build
	$(CXX) $(FLAGS) -g -fsanitize=undefined -fno-sanitize-recover=all tests/host_protocol_model.cpp -o build/host-model-ubsan
	./build/host-model-ubsan
clean:
	rm -f build/host-model build/host-model-ubsan
	-rmdir build
