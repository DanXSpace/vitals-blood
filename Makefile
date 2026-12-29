.PHONY: build check test smoke present clean
BLOOD ?= blood
build:
	mkdir -p build
	cd src && BLOOD_CPU=generic $(BLOOD) build --release --opt 3 -o ../build/vitals-blood
	strip build/vitals-blood
check:
	cd src && $(BLOOD) check
test: check
	cd src && $(BLOOD) test
	python3 tests/metrics.py
	python3 tests/app.py
	timeout 30 python3 tests/actions.py
	timeout 30 python3 tests/proc-windows.py
	python3 tests/replay-pressure.py
	python3 tests/pressure/replay.py
smoke: build
	python3 tests/layout.py
	python3 tests/endurance.py --seconds 5
present: build
	tests/present.sh
clean:
	rm -f build/vitals-blood
