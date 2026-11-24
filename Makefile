.PHONY: build test keygen push flash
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
