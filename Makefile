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
