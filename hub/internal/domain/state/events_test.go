package state_test

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
)

func TestConfigPayloadType(t *testing.T) {
	if got := (state.ConfigPayload{}).DetailType(); got != event.Namespace+".config" {
		t.Errorf("type = %q", got)
	}
}

// The checked-in fixture is the contract with the kiosk, so the struct has to parse
// it in draw order.
func TestConfigFixtureKeepsOrder(t *testing.T) {
	path := filepath.Join("..", "..", "..", "..", "fixtures", "events", "config.json")

	raw, err := os.ReadFile(path)
	if err != nil {
		t.Fatalf("read fixture: %v", err)
	}

	var env event.Envelope
	if err := json.Unmarshal(raw, &env); err != nil {
		t.Fatalf("decode envelope: %v", err)
	}

	var data state.ConfigPayload
	if err := json.Unmarshal(env.Data, &data); err != nil {
		t.Fatalf("decode data: %v", err)
	}

	if len(data.Utilities) != 2 {
		t.Fatalf("utilities = %d, want 2", len(data.Utilities))
	}
	if data.Utilities[0].Name != "weather" || data.Utilities[1].Name != "homeassistant" {
		t.Errorf("order lost: %+v", data.Utilities)
	}
	if data.Utilities[0].StalenessMS != 1_800_000 {
		t.Errorf("staleness_ms = %d", data.Utilities[0].StalenessMS)
	}
	if data.Utilities[0].Type != "weather" || data.Utilities[1].Type != "homeassistant" {
		t.Errorf("types lost: %+v", data.Utilities)
	}
}
