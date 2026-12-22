.PHONY: build run clean vita

build:
	@./.venv/bin/build

run:
	@./.venv/bin/run

clean:
	@./.venv/bin/clean

vita:
	@sh packaging/vita/build.sh
