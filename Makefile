.PHONY: build check test smoke present clean
BLOOD ?= blood
build:
	mkdir -p build
	cd src && BLOOD_CPU=generic $(BLOOD) build --release --opt 3 -o ../build/vitals-blood
	strip build/vitals-blood
check:
	cd src && $(BLOOD) check
test: check
	mkdir -p build
	cd src && $(BLOOD) test
	$(CC) -DDELIVERY_FIXTURE -Wl,--wrap=clock_gettime -O2 -pthread tests/delivery.c src/sampler.c -o build/delivery
	build/delivery
	python3 src/tests/metrics.py
	python3 tests/app.py
	src/tests/proc.sh
	$(CC) -O3 src/tests/host-pixels.c -lSDL3 -lcairo -lfontconfig -lwayland-client -lm -o build/check-pixels
	build/check-pixels
	python3 tests/replay-pressure.py
	python3 tests/pressure/replay.py
smoke: build
	src/tests/host-check.sh
	src/tests/proc-hypr.sh
	$(CC) -O2 src/metrics.c src/tests/metrics-smoke.c -o build/metrics-smoke
	build/metrics-smoke
present: build
	src/tests/host-present.sh --app
