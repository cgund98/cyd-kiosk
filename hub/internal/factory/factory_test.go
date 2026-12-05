package factory

import (
	"context"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// fake is a minimal utility built from options.
type fake struct {
	options string
}

func (f *fake) Name() string                                   { return "fake" }
func (f *fake) Refresh(context.Context) (event.Payload, error) { return nil, nil }
func (f *fake) HandleIntent(context.Context, utility.Intent) (event.Payload, error) {
	return nil, nil
}
func (f *fake) Defaults() utility.Settings {
	return utility.Settings{Interval: 30 * time.Second, Staleness: 10 * time.Minute}
}

func newFake(options []byte) (utility.Utility, error) {
	if strings.Contains(string(options), `missing`+"\n"+`broken`) {
		return nil, assertError("broken options")
	}
	return &fake{options: string(options)}, nil
}

type assertError string

func (e assertError) Error() string { return string(e) }

func registration() Registration {
	return Registration{Type: "fake", New: newFake}
}

func write(t *testing.T, body string) string {
	t.Helper()

	dir := t.TempDir()
	path := filepath.Join(dir, "config.yaml")
	if err := os.WriteFile(path, []byte(body), 0o600); err != nil {
		t.Fatalf("write config: %v", err)
	}
	return path
}

const validBody = `
broker:
  url: tcp://localhost:1883
kiosks:
  - kitchen
utilities:
  - type: fake
`

func TestLoadValid(t *testing.T) {
	cfg, err := Load(write(t, validBody))
	if err != nil {
		t.Fatalf("Load: %v", err)
	}

	if cfg.Broker.URL != "tcp://localhost:1883" {
		t.Errorf("url = %q", cfg.Broker.URL)
	}
	if len(cfg.Kiosks) != 1 || cfg.Kiosks[0] != "kitchen" {
		t.Errorf("kiosks = %v", cfg.Kiosks)
	}
}

func TestLoadMissingFile(t *testing.T) {
	if _, err := Load(filepath.Join(t.TempDir(), "nope.yaml")); err == nil {
		t.Fatal("missing file was accepted")
	}
}

func TestBrokerValidation(t *testing.T) {
	cases := map[string]string{
		"missing block":    "kiosks: [kitchen]\n",
		"missing url":      "broker:\n  username: hub\n  password: p\nkiosks: [kitchen]\n",
		"bad scheme":       "broker:\n  url: http://localhost:1883\nkiosks: [kitchen]\n",
		"user no password": "broker:\n  url: tcp://x:1883\n  username: hub\nkiosks: [kitchen]\n",
		"password no user": "broker:\n  url: tcp://x:1883\n  password: p\nkiosks: [kitchen]\n",
	}

	for name, body := range cases {
		if _, err := Load(write(t, body)); err == nil {
			t.Errorf("%s: accepted", name)
		}
	}
}

func TestBrokerSchemes(t *testing.T) {
	for _, scheme := range []string{"tcp", "ssl", "ws", "wss"} {
		body := "broker:\n  url: " + scheme + "://x:1883\nkiosks: [kitchen]\n"
		if _, err := Load(write(t, body)); err != nil {
			t.Errorf("%s: %v", scheme, err)
		}
	}
}

func TestKioskValidation(t *testing.T) {
	cases := map[string]string{
		"missing list": "broker:\n  url: tcp://x:1883\n",
		"empty list":   "broker:\n  url: tcp://x:1883\nkiosks: []\n",
		"duplicate":    "broker:\n  url: tcp://x:1883\nkiosks: [kitchen, kitchen]\n",
		"wildcard":     "broker:\n  url: tcp://x:1883\nkiosks: [kitchen+]\n",
		"slash":        "broker:\n  url: tcp://x:1883\nkiosks: [a/b]\n",
	}

	for name, body := range cases {
		if _, err := Load(write(t, body)); err == nil {
			t.Errorf("%s: accepted", name)
		}
	}
}

func TestKioskOrderIsPreserved(t *testing.T) {
	body := "broker:\n  url: tcp://x:1883\nkiosks: [hall, kitchen]\n"

	cfg, err := Load(write(t, body))
	if err != nil {
		t.Fatalf("Load: %v", err)
	}

	if cfg.Kiosks[0] != "hall" || cfg.Kiosks[1] != "kitchen" {
		t.Errorf("order lost: %v", cfg.Kiosks)
	}
}

func TestUnknownKeysFail(t *testing.T) {
	bodies := map[string]string{
		"top level": "broker:\n  url: tcp://x:1883\nkiosks: [kitchen]\nmystery: 1\n",
		"entry":     validBody + "    mystery: 1\n",
	}

	for name, body := range bodies {
		if _, err := Load(write(t, body)); err == nil {
			t.Errorf("%s: unknown key accepted", name)
		}
	}
}

func TestEnvExpansion(t *testing.T) {
	t.Setenv("MQTT_PASSWORD", "s3cret")

	body := "broker:\n  url: tcp://x:1883\n  username: hub\n  password: ${MQTT_PASSWORD}\nkiosks: [kitchen]\n"

	cfg, err := Load(write(t, body))
	if err != nil {
		t.Fatalf("Load: %v", err)
	}
	if cfg.Broker.Password != "s3cret" {
		t.Errorf("password = %q", cfg.Broker.Password)
	}
}

func TestUnsetEnvFails(t *testing.T) {
	body := "broker:\n  url: tcp://x:1883\n  username: hub\n  password: ${DEFINITELY_NOT_SET}\nkiosks: [kitchen]\n"

	if _, err := Load(write(t, body)); err == nil {
		t.Fatal("unset variable was substituted")
	}
}

func TestBuildEmptyList(t *testing.T) {
	built, err := New(registration()).Build(Config{})
	if err != nil {
		t.Fatalf("Build: %v", err)
	}
	if len(built) != 0 {
		t.Errorf("built %d utilities from an empty list", len(built))
	}
}

func TestBuildUnknownType(t *testing.T) {
	cfg := Config{Utilities: []Entry{{Type: "nope"}}}

	_, err := New(registration()).Build(cfg)
	if err == nil {
		t.Fatal("unknown type accepted")
	}
	if !strings.Contains(err.Error(), "fake") {
		t.Errorf("error does not list known types: %v", err)
	}
}

func TestBuildDuplicateName(t *testing.T) {
	cfg := Config{Utilities: []Entry{{Type: "fake"}, {Type: "fake"}}}

	if _, err := New(registration()).Build(cfg); err == nil {
		t.Fatal("duplicate name accepted")
	}
}

func TestBuildMerge(t *testing.T) {
	poll := Duration{0}
	staleness := Duration{45 * time.Minute}

	cfg := Config{Utilities: []Entry{{
		Type:      "fake",
		Name:      "wet",
		Poll:      &poll,
		Staleness: &staleness,
	}}}

	built, err := New(registration()).Build(cfg)
	if err != nil {
		t.Fatalf("Build: %v", err)
	}

	// Interval keeps the default, poll is explicitly zero, staleness is overridden.
	if built[0].Settings.Interval != 30*time.Second {
		t.Errorf("interval = %v", built[0].Settings.Interval)
	}
	if built[0].Settings.Poll != 0 {
		t.Errorf("poll = %v, want 0", built[0].Settings.Poll)
	}
	if built[0].Settings.Staleness != 45*time.Minute {
		t.Errorf("staleness = %v", built[0].Settings.Staleness)
	}
}

func TestBuildDefaultsNameAndTitle(t *testing.T) {
	cfg := Config{Utilities: []Entry{{Type: "fake"}}}

	built, err := New(registration()).Build(cfg)
	if err != nil {
		t.Fatalf("Build: %v", err)
	}

	if built[0].Name != "fake" {
		t.Errorf("name = %q", built[0].Name)
	}
	if built[0].Title != "fake" {
		t.Errorf("title = %q", built[0].Title)
	}
}

func TestBuildKeepsFileOrder(t *testing.T) {
	cfg := Config{Utilities: []Entry{
		{Type: "fake", Name: "first", Title: "First"},
		{Type: "fake", Name: "second", Title: "Second"},
	}}

	built, err := New(registration()).Build(cfg)
	if err != nil {
		t.Fatalf("Build: %v", err)
	}

	if built[0].Name != "first" || built[1].Name != "second" {
		t.Errorf("order lost: %s, %s", built[0].Name, built[1].Name)
	}
	if built[0].Title != "First" {
		t.Errorf("title = %q", built[0].Title)
	}
}

func TestBuildInvalidName(t *testing.T) {
	cfg := Config{Utilities: []Entry{{Type: "fake", Name: "Wet"}}}

	if _, err := New(registration()).Build(cfg); err == nil {
		t.Fatal("invalid name accepted")
	}
}

func TestBuildZeroIntervalFails(t *testing.T) {
	zero := Duration{0}
	cfg := Config{Utilities: []Entry{{Type: "fake", Interval: &zero}}}

	if _, err := New(registration()).Build(cfg); err == nil {
		t.Fatal("zero interval accepted")
	}
}

func TestDurationParsing(t *testing.T) {
	body := `
broker:
  url: tcp://x:1883
kiosks: [kitchen]
utilities:
  - type: fake
    interval: 45s
    poll: 10m
    staleness: 30m
`
	cfg, err := Load(write(t, body))
	if err != nil {
		t.Fatalf("Load: %v", err)
	}

	built, err := New(registration()).Build(cfg)
	if err != nil {
		t.Fatalf("Build: %v", err)
	}

	if built[0].Settings.Interval != 45*time.Second {
		t.Errorf("interval = %v", built[0].Settings.Interval)
	}
	if built[0].Settings.Poll != 10*time.Minute {
		t.Errorf("poll = %v", built[0].Settings.Poll)
	}
}

func TestBadDurationFails(t *testing.T) {
	body := `
broker:
  url: tcp://x:1883
kiosks: [kitchen]
utilities:
  - type: fake
    interval: soon
`
	if _, err := Load(write(t, body)); err == nil {
		t.Fatal("unparseable duration accepted")
	}
}

// The shipped example must load, or the docs and the code disagree.
func TestExampleConfigLoads(t *testing.T) {
	t.Setenv("MQTT_PASSWORD", "placeholder")

	path := filepath.Join("..", "..", "config.example.yaml")
	if _, err := os.Stat(path); err != nil {
		t.Skipf("example config not found: %v", err)
	}

	cfg, err := Load(path)
	if err != nil {
		t.Fatalf("Load example: %v", err)
	}

	if len(cfg.Kiosks) == 0 {
		t.Error("example has no kiosks")
	}
	if len(cfg.Utilities) == 0 {
		t.Fatal("example has no utilities")
	}

	built, err := New(Registration{Type: "weather", New: func([]byte) (utility.Utility, error) {
		return &fake{}, nil
	}}).Build(cfg)
	if err != nil {
		t.Fatalf("Build example: %v", err)
	}

	if built[0].Title != "Bristol" {
		t.Errorf("title = %q", built[0].Title)
	}
	if built[0].Settings.Poll != 10*time.Minute {
		t.Errorf("poll = %v", built[0].Settings.Poll)
	}
	if built[0].Settings.Staleness != 30*time.Minute {
		t.Errorf("staleness = %v", built[0].Settings.Staleness)
	}
}
