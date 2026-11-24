.PHONY: build test test-bridge keygen push flash sim
build:
	uvx --python 3.12 platformio run -d firmware
test: test-bridge
	uvx --python 3.12 platformio test -d firmware -e native
keygen:
	tools/keygen.sh
push:
	tools/push.sh $(DEVICE)
flash:
	uvx --python 3.12 platformio run -d firmware -t upload --upload-port $(PORT)
test-bridge:
	python3 -m unittest discover -s bridge
	cd claude && python3 -m unittest
sim:
	uvx --python 3.12 platformio run -d firmware -e sim
	firmware/.pio/build/sim/program

check-sim:
	uvx --python 3.12 platformio run -d firmware -e sim
	firmware/.pio/build/sim/program --check
