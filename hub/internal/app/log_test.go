package app_test

import (
	"bytes"
	"context"
	"encoding/json"
	"log/slog"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/memstate"
	"github.com/cgund98/cyd-kiosk/hub/internal/app"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
	"github.com/cgund98/cyd-kiosk/hub/internal/testsupport"
)

// described is a fake utility that reports options, like a real adapter.
type described struct {
	*testsupport.Utility
	options map[string]any
}

func (d described) Describe() map[string]any { return d.options }

// syncBuffer lets a test read what the hub logged while the hub is still writing.
// bytes.Buffer alone races under -race, because the loop goroutine logs at the same
// time the test looks for a line.
type syncBuffer struct {
	mu  sync.Mutex
	buf bytes.Buffer
}

func (b *syncBuffer) Write(p []byte) (int, error) {
	b.mu.Lock()
	defer b.mu.Unlock()

	return b.buf.Write(p)
}

func (b *syncBuffer) String() string {
	b.mu.Lock()
	defer b.mu.Unlock()

	return b.buf.String()
}

// startWithLog runs a hub with a JSON logger and returns what it logged.
func startWithLog(t *testing.T, register func(*app.Hub) error, kiosks []string) string {
	t.Helper()

	buffer := &syncBuffer{}
	logger := slog.New(slog.NewJSONHandler(buffer, &slog.HandlerOptions{Level: slog.LevelDebug}))

	clock := testsupport.NewClock()
	broker := testsupport.NewBroker()

	hub := app.New(app.Params{
		Broker: broker,
		State:  memstate.New(),
		Clock:  clock,
		IDs:    testsupport.NewIDs(),
		Events: event.NewFactory(event.SourceHub, clock.Now, testsupport.NewIDs().NewID),
		Kiosks: kiosks,
		Logger: logger,
	})

	if err := register(hub); err != nil {
		t.Fatalf("register: %v", err)
	}

	ctx, cancel := context.WithCancel(context.Background())
	done := make(chan struct{})
	go func() {
		defer close(done)
		_ = hub.Run(ctx)
	}()

	// Let Run reach the log line, then stop.
	deadline := time.Now().Add(time.Second)
	for !strings.Contains(buffer.String(), "utility enabled") {
		if time.Now().After(deadline) {
			break
		}
		time.Sleep(time.Millisecond)
	}

	cancel()
	<-done

	return buffer.String()
}

func TestStartupLogNamesEveryUtility(t *testing.T) {
	logged := startWithLog(t, func(h *app.Hub) error {
		for _, name := range []string{"weather", "calendar"} {
			if err := h.Register(name, strings.ToUpper(name), testsupport.NewUtility(name), utility.Settings{
				Interval:  30 * time.Second,
				Poll:      10 * time.Minute,
				Staleness: 30 * time.Minute,
			}); err != nil {
				return err
			}
		}
		return nil
	}, []string{"kitchen", "hall"})

	for _, want := range []string{
		"hub started",
		"utility enabled",
		`"utility":"weather"`,
		`"utility":"calendar"`,
		`"title":"WEATHER"`,
		`"interval":"30s"`,
		`"poll":"10m0s"`,
		`"staleness":"30m0s"`,
		`"kiosks":["kitchen","hall"]`,
		`"utilities":2`,
	} {
		if !strings.Contains(logged, want) {
			t.Errorf("log lacks %q\n%s", want, logged)
		}
	}
}

func TestStartupLogIncludesAdapterOptions(t *testing.T) {
	logged := startWithLog(t, func(h *app.Hub) error {
		u := described{
			Utility: testsupport.NewUtility("weather"),
			options: map[string]any{"latitude": 51.45, "longitude": -2.58},
		}
		return h.Register("weather", "Bristol", u, utility.Settings{Interval: time.Hour})
	}, []string{"kitchen"})

	if !strings.Contains(logged, `"options":{`) {
		t.Errorf("options are not grouped:\n%s", logged)
	}
	for _, want := range []string{`"latitude":51.45`, `"longitude":-2.58`} {
		if !strings.Contains(logged, want) {
			t.Errorf("log lacks %q\n%s", want, logged)
		}
	}
}

func TestStartupLogSaysWhatPollZeroMeans(t *testing.T) {
	logged := startWithLog(t, func(h *app.Hub) error {
		return h.Register("weather", "Bristol", testsupport.NewUtility("weather"),
			utility.Settings{Interval: time.Second, Poll: 0})
	}, []string{"kitchen"})

	if !strings.Contains(logged, `"poll":"every interval"`) {
		t.Errorf("poll zero is not explained:\n%s", logged)
	}
}

func TestStartupLogWarnsWhenNothingIsConfigured(t *testing.T) {
	logged := startWithLog(t, func(*app.Hub) error { return nil }, []string{"kitchen"})

	if !strings.Contains(logged, "no utilities are configured") {
		t.Errorf("no warning for an empty hub:\n%s", logged)
	}
}

// Every line must be valid JSON, so a log collector can parse it.
func TestStartupLogIsValidJSON(t *testing.T) {
	logged := startWithLog(t, func(h *app.Hub) error {
		u := described{
			Utility: testsupport.NewUtility("weather"),
			options: map[string]any{"latitude": 1.5},
		}
		return h.Register("weather", "Bristol", u, utility.Settings{Interval: time.Hour})
	}, []string{"kitchen"})

	for _, line := range strings.Split(strings.TrimSpace(logged), "\n") {
		var entry map[string]any
		if err := json.Unmarshal([]byte(line), &entry); err != nil {
			t.Errorf("line is not JSON: %v\n%s", err, line)
		}
	}
}
