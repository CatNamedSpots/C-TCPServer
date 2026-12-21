.PHONY: all debug release run test sanitize build-sanitize clean rebuild help

all: debug

debug build-sanitize: build_type = Debug
release: build_type = Release
release: testing = OFF
debug build-sanitize: testing = ON
build-sanitize: extra_flags = -DENABLE_SANITIZERS=ON

build_dir = build/$@
build-sanitize: build_dir = build/sanitize
debug release build-sanitize:
	cmake -S . -B $(build_dir) -DCMAKE_BUILD_TYPE=$(build_type) -DBUILD_TESTING=$(testing) $(extra_flags)
	cmake --build $(build_dir) --parallel

sanitize: build-sanitize
	ctest --test-dir build/sanitize --output-on-failure --no-tests=error

run: debug
	cmake --build build/debug --target run

test: debug
	ctest --test-dir build/debug --output-on-failure --no-tests=error

clean:
	rm -rf build

rebuild: clean
	$(MAKE) debug

help:
	@echo "make [debug]   Build in Debug mode"
	@echo "make release   Build in Release mode"
	@echo "make run       Run the debug executable"
	@echo "make test      Run debug tests"
	@echo "make sanitize  Run tests with ASan and UBSan"
	@echo "make clean     Remove build/"
	@echo "make rebuild   Clean and build in Debug mode"
	@echo "make help      Show these commands"
