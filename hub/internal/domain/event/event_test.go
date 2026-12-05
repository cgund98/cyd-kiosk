package event_test

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
)

func fixedFactory() *event.Factory {
	at := time.Date(2026, 12, 4, 12, 0, 0, 0, time.UTC)
	id := 0
	return event.NewFactory(event.SourceHub, func() time.Time { return at }, func() string {
		id++
		return "m-1"
	})
}

func TestNewSetsStandardAttributes(t *testing.T) {
	env, err := fixedFactory().New(state.ConfigPayload{})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	if env.SpecVersion != "1.0" {
		t.Errorf("specversion = %q", env.SpecVersion)
	}
	if env.Source != "/hub" {
		t.Errorf("source = %q", env.Source)
	}
	if env.DataContentType != "application/json" {
		t.Errorf("datacontenttype = %q", env.DataContentType)
	}
	if !env.Time.Equal(time.Date(2026, 12, 4, 12, 0, 0, 0, time.UTC)) {
		t.Errorf("time = %v", env.Time)
	}
	if env.Type != "cyd-desk.v1.config" {
		t.Errorf("type = %q", env.Type)
	}
}

func TestAgeIsWholeMilliseconds(t *testing.T) {
	env, err := fixedFactory().New(state.ConfigPayload{})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	env = env.WithAge(1500*time.Second + 250*time.Millisecond)
	if env.Age == nil {
		t.Fatal("age is nil")
	}
	if *env.Age != 1_500_250 {
		t.Errorf("age = %d, want 1500250", *env.Age)
	}

	raw, err := json.Marshal(env)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	if !strings.Contains(string(raw), `"age":1500250`) {
		t.Errorf("age is not an integer in JSON: %s", raw)
	}
}

func TestNegativeAgeClampsToZero(t *testing.T) {
	env, err := fixedFactory().New(state.ConfigPayload{})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	env = env.WithAge(-time.Second)
	if env.Age == nil || *env.Age != 0 {
		t.Errorf("age = %v, want 0", env.Age)
	}
}

// The envelope is meant to stay lean: subject and schema were dropped.
func TestNoSubjectOrSchemaKeys(t *testing.T) {
	env, err := fixedFactory().New(state.ConfigPayload{})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	raw, err := json.Marshal(env.WithAge(time.Second))
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}

	for _, key := range []string{`"subject"`, `"schema"`} {
		if strings.Contains(string(raw), key) {
			t.Errorf("%s appears in the envelope: %s", key, raw)
		}
	}
}

func TestParseType(t *testing.T) {
	cases := []struct {
		typ      string
		kind     event.Kind
		utility  string
		wantGood bool
	}{
		{"cyd-desk.v1.state.weather", event.KindState, "weather", true},
		{event.IntentType("homeassistant"), event.KindIntent, "homeassistant", true},
		{event.RefusedType(), event.KindRefused, "", true},
		{event.FailedType(), event.KindFailed, "", true},
		{event.ConfigType(), event.KindConfig, "", true},
		{"cyd-desk.v1.state.BadName", event.KindUnknown, "", false},
		{"org.example.cyd-desk.v1.state.weather", event.KindUnknown, "", false},
		{"cyd-desk.v2.state.weather", event.KindUnknown, "", false},
		{"cyd-desk.v1.toast", event.KindUnknown, "", false},
		{"", event.KindUnknown, "", false},
	}

	for _, tc := range cases {
		kind, utility, ok := event.ParseType(tc.typ)
		if ok != tc.wantGood {
			t.Errorf("ParseType(%q) ok = %v, want %v", tc.typ, ok, tc.wantGood)
			continue
		}
		if !ok {
			continue
		}
		if kind != tc.kind || utility != tc.utility {
			t.Errorf("ParseType(%q) = %v, %q, want %v, %q", tc.typ, kind, utility, tc.kind, tc.utility)
		}
	}
}

func TestEveryTypeUsesTheConstantPrefix(t *testing.T) {
	for _, typ := range []string{
		event.Namespace + ".state.weather",
		event.IntentType("weather"),
		event.RefusedType(),
		event.FailedType(),
		event.ConfigType(),
	} {
		if !strings.HasPrefix(typ, event.Namespace+".") {
			t.Errorf("%q does not start with the prefix", typ)
		}
	}
}

func TestTopics(t *testing.T) {
	cases := map[string]struct{ got, want string }{
		"state":  {event.StateTopic("kitchen", "weather"), "kiosk/kitchen/state/weather"},
		"event":  {event.EventTopic("kitchen"), "kiosk/kitchen/event"},
		"intent": {event.IntentTopic("kitchen"), "kiosk/kitchen/intent"},
		"config": {event.ConfigTopic("kitchen"), "kiosk/kitchen/config"},
	}

	for name, tc := range cases {
		if tc.got != tc.want {
			t.Errorf("%s topic = %q, want %q", name, tc.got, tc.want)
		}
	}
}

func TestParseIntentTopic(t *testing.T) {
	cases := []struct {
		topic string
		kiosk string
		ok    bool
	}{
		{"kiosk/kitchen/intent", "kitchen", true},
		{"kiosk/hall-2_x/intent", "hall-2_x", true},
		{"kiosk/kitchen/state/weather", "", false},
		{"kiosk/kitchen+wild/intent", "", false},
		{"kiosk//intent", "", false},
		{"kitchen/intent", "", false},
	}

	for _, tc := range cases {
		kiosk, ok := event.ParseIntentTopic(tc.topic)
		if ok != tc.ok || kiosk != tc.kiosk {
			t.Errorf("ParseIntentTopic(%q) = %q, %v; want %q, %v", tc.topic, kiosk, ok, tc.kiosk, tc.ok)
		}
	}
}

func TestValidatorsRejectWildcards(t *testing.T) {
	for _, id := range []string{"kitchen", "hall-2_x", "", "kitchen/living", "kit+", "a#"} {
		want := id == "kitchen" || id == "hall-2_x"
		if got := event.ValidKioskID(id); got != want {
			t.Errorf("ValidKioskID(%q) = %v, want %v", id, got, want)
		}
	}

	for _, name := range []string{"weather", "home_assistant", "Bad", "1weather", "wet/her"} {
		want := name == "weather" || name == "home_assistant"
		if got := event.ValidUtility(name); got != want {
			t.Errorf("ValidUtility(%q) = %v, want %v", name, got, want)
		}
	}
}

// The checked-in fixtures are the contract with the kiosk.
func TestFixturesDecode(t *testing.T) {
	dir := filepath.Join("..", "..", "..", "..", "fixtures", "events")

	entries, err := os.ReadDir(dir)
	if err != nil {
		t.Fatalf("read fixtures: %v", err)
	}

	for _, entry := range entries {
		raw, err := os.ReadFile(filepath.Join(dir, entry.Name()))
		if err != nil {
			t.Fatalf("read %s: %v", entry.Name(), err)
		}

		var env event.Envelope
		if err := json.Unmarshal(raw, &env); err != nil {
			t.Errorf("%s: %v", entry.Name(), err)
			continue
		}

		if env.SpecVersion != event.SpecVersion {
			t.Errorf("%s: specversion = %q", entry.Name(), env.SpecVersion)
			continue
		}
		if _, _, ok := event.ParseType(env.Type); !ok {
			t.Errorf("%s: type %q does not parse", entry.Name(), env.Type)
		}
	}
}

// Every error fixture names the utility it belongs to, because the kiosk marks one
// tile from that field. A fixture without it would describe a hub that no longer
// exists.
func TestErrorFixturesNameTheirUtility(t *testing.T) {
	dir := filepath.Join("..", "..", "..", "..", "fixtures", "events")

	for _, name := range []string{"error.failed.json", "error.refused.json"} {
		raw, err := os.ReadFile(filepath.Join(dir, name))
		if err != nil {
			t.Fatalf("read %s: %v", name, err)
		}

		var env event.Envelope
		if err := json.Unmarshal(raw, &env); err != nil {
			t.Fatalf("%s: %v", name, err)
		}

		var data struct {
			Utility string `json:"utility"`
		}
		if err := json.Unmarshal(env.Data, &data); err != nil {
			t.Fatalf("%s: data: %v", name, err)
		}
		if !event.ValidUtility(data.Utility) {
			t.Errorf("%s: utility = %q, want a utility name", name, data.Utility)
		}
	}
}
