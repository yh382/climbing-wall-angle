CXXFLAGS = -std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined

.PHONY: test preview clean
test: | build
	clang++ $(CXXFLAGS) host/test.cpp -o build/test && ./build/test
preview: | build
	clang++ $(CXXFLAGS) host/preview.cpp -o build/preview && python3 host/preview.py
build:
	mkdir -p build
clean:
	rm -rf build
