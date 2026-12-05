.PHONY: docs
docs:
	@mdbook build docs

.PHONY: docs-serve
docs-serve:
	@mdbook serve docs --open

.PHONY: docs-check
docs-check:
	@bash scripts/check-doc-links.sh

.PHONY: hub-build
hub-build:
	@cd hub && go build ./...

.PHONY: hub-test
hub-test:
	@cd hub && go test -race ./...

.PHONY: hub-lint
hub-lint:
	@cd hub && go fmt ./...
	@cd hub && golangci-lint run

.PHONY: hub-run
hub-run:
	@cd hub && dotenvx run --env-file=.env -- go run ./cmd/hub

# The integration test needs the broker from docker-compose.yaml.
.PHONY: hub-integration
hub-integration:
	@cd hub && MQTT_TEST_URL=$${MQTT_TEST_URL:-tcp://localhost:1883} go test -race ./internal/adapters/mqttbroker/ -v

# The kiosk's portable layer (domain, wire, app, ports) builds on a host. The
# device layers (board, mqtt, ui, storage) need the PlatformIO toolchain.
KIOSK_PORTABLE := $(wildcard kiosk/src/domain/*.cpp kiosk/src/wire/*.cpp \
	kiosk/src/app/*.cpp kiosk/src/ports/*.cpp)
KIOSK_TESTS := $(wildcard kiosk/test/native/*.cpp)
KIOSK_BUILD := .build/kiosk

.PHONY: kiosk-test
kiosk-test:
	@mkdir -p $(KIOSK_BUILD)
	@$(CXX) -std=c++17 -O1 -g -Wall -Wextra -Werror -Ikiosk/src -o $(KIOSK_BUILD)/tests \
		$(KIOSK_PORTABLE) $(KIOSK_TESTS)
	@$(KIOSK_BUILD)/tests
	@python3 kiosk/test/native/test_site_env.py
	@python3 kiosk/test/native/test_load_site_env.py

.PHONY: kiosk-lint
kiosk-lint:
	@bash scripts/check-kiosk-layers.sh

.PHONY: kiosk-flash
kiosk-flash:
	@cd kiosk && pio run -t upload

# Boot output only appears if the monitor is attached when the board resets, and
# nothing on the device persists it. This target opens the monitor and tells you to
# press the board's reset button.
.PHONY: kiosk-monitor
kiosk-monitor:
	@printf 'Press the board reset button to see the boot lines. Ctrl+C to quit.\n'
	@cd kiosk && pio device monitor -f default -f time
