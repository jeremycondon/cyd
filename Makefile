.PHONY: build test test-bridge keygen push flash sim
PKG ?= rack
build:
	uvx --python 3.12 platformio run -d firmware -e rack -e desk
test: test-bridge
	uvx --python 3.12 platformio test -d firmware -e native
keygen:
	tools/keygen.sh
push:
	PKG=$(PKG) tools/push.sh $(DEVICE)
flash:
	uvx --python 3.12 platformio run -d firmware -e $(PKG) -t upload --upload-port $(PORT)
test-bridge:
	python3 -m unittest discover -s bridge
	cd claude && python3 -m unittest
sim:
	uvx --python 3.12 platformio run -d firmware -e sim
	firmware/.pio/build/sim/program

check-sim:
	uvx --python 3.12 platformio run -d firmware -e sim
	firmware/.pio/build/sim/program --check
