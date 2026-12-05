package app_test

import (
	"context"
	"encoding/json"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/memstate"
	"github.com/cgund98/cyd-kiosk/hub/internal/app"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
	"github.com/cgund98/cyd-kiosk/hub/internal/testsupport"
)

const testKiosk = "kitchen"

// errorPayload is the union of the two error payloads, for assertions on the wire
// bytes rather than on a specific Go struct.
type errorPayload struct {
	Code      string `json:"code"`
	Message   string `json:"message"`
	Retryable *bool  `json:"retryable"`
	Utility   string `json:"utility"`
}

type harness struct {
	hub    *app.Hub
	broker *testsupport.Broker
	clock  *testsupport.Clock
	state  *memstate.Store
	ids    *testsupport.IDs
	cancel context.CancelFunc
	done   chan struct{}
}

func newHarness(t *testing.T, units ...*testsupport.Utility) *harness {
	t.Helper()

	h := &harness{
		broker: testsupport.NewBroker(),
		clock:  testsupport.NewClock(),
		state:  memstate.New(),
		ids:    testsupport.NewIDs(),
	}

	h.hub = app.New(app.Params{
		Broker: h.broker,
		State:  h.state,
		Clock:  h.clock,
		IDs:    h.ids,
		Events: event.NewFactory(event.SourceHub, h.clock.Now, h.ids.NewID),
		Kiosks: []string{testKiosk},
	})

	return h
}

func (h *harness) register(t *testing.T, u *testsupport.Utility, settings utility.Settings) {
	t.Helper()

	if err := h.hub.Register(u.Name(), "Test", u, settings); err != nil {
		t.Fatalf("register %s: %v", u.Name(), err)
	}
}

func (h *harness) start(ctx context.Context) {
	ctx, h.cancel = context.WithCancel(ctx)
	h.done = make(chan struct{})

	go func() {
		defer close(h.done)
		_ = h.hub.Run(ctx)
	}()
}

func (h *harness) stop() {
	h.cancel()
	<-h.done
}

// want waits until at least n messages have been published. It never moves the
// clock, so it cannot trigger a tick of its own.
func (h *harness) want(t *testing.T, n int) {
	t.Helper()

	deadline := time.Now().Add(2 * time.Second)
	for len(h.broker.Published()) < n {
		if time.Now().After(deadline) {
			t.Fatalf("only %d of %d messages published", len(h.broker.Published()), n)
		}
		time.Sleep(time.Millisecond)
	}
}

// advance moves the fake clock forward in small steps until n messages have been
// published, stopping after total. Small steps matter: a loop registers its next
// timer after it finishes a tick, so one big jump can land before that timer
// exists and be missed.
func (h *harness) advance(t *testing.T, n int, total time.Duration) {
	t.Helper()

	const step = time.Second

	var moved time.Duration
	deadline := time.Now().Add(2 * time.Second)

	for len(h.broker.Published()) < n {
		if moved >= total || time.Now().After(deadline) {
			t.Fatalf("only %d of %d messages published after %v", len(h.broker.Published()), n, moved)
		}
		h.clock.Advance(step)
		moved += step
		time.Sleep(2 * time.Millisecond)
	}
}

func decode[T any](t *testing.T, m domain.Message) T {
	t.Helper()

	var env event.Envelope
	if err := json.Unmarshal(m.Payload, &env); err != nil {
		t.Fatalf("decode envelope: %v", err)
	}

	var out T
	if err := json.Unmarshal(env.Data, &out); err != nil {
		t.Fatalf("decode data: %v", err)
	}

	return out
}

func envelopeOf(t *testing.T, m domain.Message) event.Envelope {
	t.Helper()

	var env event.Envelope
	if err := json.Unmarshal(m.Payload, &env); err != nil {
		t.Fatalf("decode envelope: %v", err)
	}
	return env
}

func firstOfType(msgs []domain.Message, kind event.Kind) (domain.Message, bool) {
	for _, m := range msgs {
		env := event.Envelope{}
		if err := json.Unmarshal(m.Payload, &env); err != nil {
			continue
		}
		gotKind, _, ok := event.ParseType(env.Type)
		if ok && gotKind == kind {
			return m, true
		}
	}
	return domain.Message{}, false
}

func TestConfigIsPublishedBeforeState(t *testing.T) {
	h := newHarness(t)
	h.register(t, testsupport.NewUtility("weather"), utility.Settings{Interval: 30 * time.Second})
	h.start(context.Background())
	h.want(t, 2)
	h.stop()

	msgs := h.broker.Published()
	if len(msgs) < 2 {
		t.Fatalf("published %d messages", len(msgs))
	}

	if msgs[0].Topic != "kiosk/kitchen/config" {
		t.Errorf("first publish went to %q", msgs[0].Topic)
	}
	if !msgs[0].Retain {
		t.Error("config is not retained")
	}

	data := decode[state.ConfigPayload](t, msgs[0])
	if len(data.Utilities) != 1 || data.Utilities[0].Name != "weather" {
		t.Errorf("config payload = %+v", data)
	}
	if data.Utilities[0].Type != "weather" {
		t.Errorf("type = %q, want the implementation's type", data.Utilities[0].Type)
	}
	if data.Utilities[0].StalenessMS != 0 {
		t.Errorf("staleness_ms = %d", data.Utilities[0].StalenessMS)
	}
}

// Two instances of one type differ by name only, and both go on the wire. A kiosk
// picks its view from type, so this is what lets a config edit add a second one
// without a reflash.
func TestTwoInstancesOfOneTypeAreBothPublished(t *testing.T) {
	h := newHarness(t)
	for _, name := range []string{"bristol", "cardiff"} {
		if err := h.hub.Register(name, name+" title", testsupport.NewUtility("weather"),
			utility.Settings{Interval: 30 * time.Second}); err != nil {
			t.Fatalf("register %s: %v", name, err)
		}
	}
	h.start(context.Background())
	h.want(t, 2)
	h.stop()

	data := decode[state.ConfigPayload](t, h.broker.Published()[0])
	if len(data.Utilities) != 2 {
		t.Fatalf("utilities = %d, want 2", len(data.Utilities))
	}
	for i, want := range []string{"bristol", "cardiff"} {
		if data.Utilities[i].Name != want {
			t.Errorf("utilities[%d].name = %q, want %q", i, data.Utilities[i].Name, want)
		}
		if data.Utilities[i].Type != "weather" {
			t.Errorf("utilities[%d].type = %q", i, data.Utilities[i].Type)
		}
	}
}

func TestStateIsRetainedWithAge(t *testing.T) {
	h := newHarness(t)
	h.register(t, testsupport.NewUtility("weather"), utility.Settings{
		Interval: 30 * time.Second,
		Poll:     10 * time.Minute,
	})
	h.start(context.Background())

	// One config and one state on the first tick.
	h.want(t, 2)
	// No poll is due, so the value is republished with a larger age.
	h.advance(t, 3, 2*time.Minute)
	h.stop()

	msgs := h.broker.Published()
	stateMsg, ok := firstOfType(msgs, event.KindState)
	if !ok {
		t.Fatal("no state event published")
	}
	if !stateMsg.Retain {
		t.Error("state is not retained")
	}
	if stateMsg.Topic != "kiosk/kitchen/state/weather" {
		t.Errorf("state topic = %q", stateMsg.Topic)
	}

	env := envelopeOf(t, stateMsg)
	if env.Age == nil {
		t.Fatal("state has no age")
	}

	// The last state event is older than the first, because no poll was due.
	last := msgs[len(msgs)-1]
	lastEnv := envelopeOf(t, last)
	if lastEnv.Age == nil || *lastEnv.Age <= *env.Age {
		t.Errorf("age did not climb: first %d last %d", *env.Age, *lastEnv.Age)
	}
}

func TestFailureIsNotRetainedAndKeepsTheValue(t *testing.T) {
	h := newHarness(t)
	failing := testsupport.NewUtility("weather", testsupport.Result{Err: utility.Fail("network", "dial", true)})
	h.register(t, failing, utility.Settings{Interval: 30 * time.Second})
	h.start(context.Background())
	h.want(t, 2)
	h.stop()

	msg, ok := firstOfType(h.broker.Published(), event.KindFailed)
	if !ok {
		t.Fatal("no error event published")
	}
	if msg.Retain {
		t.Error("error event is retained")
	}
	if msg.Topic != "kiosk/kitchen/event" {
		t.Errorf("error topic = %q", msg.Topic)
	}

	data := decode[errorPayload](t, msg)
	if data.Code != "network" {
		t.Errorf("code = %q", data.Code)
	}
	if data.Retryable == nil || !*data.Retryable {
		t.Errorf("retryable = %v, want true", data.Retryable)
	}
	// The kiosk marks one tile from this, so it has to be the utility's name.
	if data.Utility != "weather" {
		t.Errorf("utility = %q, want weather", data.Utility)
	}

	if _, ok := h.state.Get("weather"); ok {
		t.Error("a failed first refresh wrote a record")
	}
}

func TestFailingUtilityPublishesOnEveryTick(t *testing.T) {
	h := newHarness(t)
	failing := testsupport.NewUtility("weather", testsupport.Result{Err: utility.Fail("network", "dial", true)})
	h.register(t, failing, utility.Settings{Interval: 30 * time.Second})
	h.start(context.Background())

	h.advance(t, 3, 2*time.Minute)
	h.stop()

	errors := 0
	for _, m := range h.broker.Published() {
		if env := envelopeOf(t, m); env.Type == event.FailedType() {
			errors++
		}
	}
	if errors < 2 {
		t.Errorf("published %d error events, want one per tick", errors)
	}
}

func TestPollGateSkipsRefreshButKeepsHeartbeat(t *testing.T) {
	h := newHarness(t)
	u := testsupport.NewUtility("weather")
	h.register(t, u, utility.Settings{
		Interval: 30 * time.Second,
		Poll:     10 * time.Minute,
	})
	h.start(context.Background())

	h.want(t, 2)                   // config + first state
	h.advance(t, 3, 2*time.Minute) // second state, no poll
	h.stop()

	if got := u.RefreshesCount(); got != 1 {
		t.Errorf("refreshed %d times, want 1", got)
	}
}

func TestZeroPollRefreshesEveryTick(t *testing.T) {
	h := newHarness(t)
	u := testsupport.NewUtility("weather")
	h.register(t, u, utility.Settings{Interval: 30 * time.Second, Poll: 0})
	h.start(context.Background())

	h.want(t, 2)
	h.advance(t, 3, 2*time.Minute)
	h.stop()

	if got := u.RefreshesCount(); got != 2 {
		t.Errorf("refreshed %d times, want 2", got)
	}
}

func TestRecoveryClearsTheFailure(t *testing.T) {
	h := newHarness(t)
	recovering := testsupport.NewUtility("weather",
		testsupport.Result{Err: utility.Fail("network", "dial", true)},
		testsupport.Result{Value: testsupport.FakePayload{Value: "yes"}},
	)
	h.register(t, recovering, utility.Settings{Interval: 30 * time.Second, Poll: 0})
	h.start(context.Background())

	h.want(t, 2)                   // config + failure
	h.advance(t, 3, 2*time.Minute) // state replaces failure
	h.stop()

	if _, ok := h.state.Failure("weather"); ok {
		t.Error("failure survived a successful refresh")
	}
	if _, ok := h.state.Get("weather"); !ok {
		t.Error("no record after recovery")
	}
}

func TestRegisterRejectsDuplicates(t *testing.T) {
	h := newHarness(t)
	h.register(t, testsupport.NewUtility("weather"), utility.Settings{})

	err := h.hub.Register("weather", "Again", testsupport.NewUtility("weather"), utility.Settings{})
	if err == nil {
		t.Fatal("duplicate registration accepted")
	}
}

// sendIntent delivers an intent to the hub and waits for one reply.
func (h *harness) sendIntent(t *testing.T, utilityName string, data map[string]any) domain.Message {
	t.Helper()

	body, err := json.Marshal(data)
	if err != nil {
		t.Fatalf("marshal intent data: %v", err)
	}

	env := event.Envelope{
		SpecVersion:     event.SpecVersion,
		ID:              "m-100",
		Source:          "/kiosk/kitchen",
		Type:            event.IntentType(utilityName),
		Time:            h.clock.Now(),
		DataContentType: "application/json",
		Data:            body,
	}

	payload, err := json.Marshal(env)
	if err != nil {
		t.Fatalf("marshal intent: %v", err)
	}

	before := len(h.broker.Published())
	delivered := h.broker.Deliver(context.Background(), event.IntentSubscription, domain.Message{
		Topic:   "kiosk/kitchen/intent",
		Payload: payload,
	})
	if !delivered {
		t.Fatal("no intent handler registered")
	}

	deadline := time.Now().Add(2 * time.Second)
	for len(h.broker.Published()) == before {
		if time.Now().After(deadline) {
			t.Fatal("intent got no reply")
		}
		time.Sleep(time.Millisecond)
	}

	return h.broker.Published()[before]
}

func TestIntentSuccessCarriesCorrelation(t *testing.T) {
	h := newHarness(t)
	u := testsupport.NewUtility("weather")
	u.Intents = []testsupport.Result{{Value: testsupport.FakePayload{Value: "yes"}}}
	h.register(t, u, utility.Settings{Interval: time.Hour})
	h.start(context.Background())
	h.want(t, 2) // config + state

	reply := h.sendIntent(t, "weather", map[string]any{
		"id":     "t-1",
		"target": "light.kitchen",
		"verb":   "toggle",
	})
	h.stop()

	env := envelopeOf(t, reply)
	if env.CorrelationID != "t-1" {
		t.Errorf("correlationid = %q", env.CorrelationID)
	}
	if kind, _, _ := event.ParseType(env.Type); kind != event.KindState {
		t.Errorf("reply type = %q, want a state event", env.Type)
	}
	if !reply.Retain {
		t.Error("state reply is not retained")
	}
	if u.LastIntent().KioskID != "kitchen" {
		t.Errorf("kiosk id = %q, want kitchen", u.LastIntent().KioskID)
	}
}

func TestIntentRefusedUsesRefusedType(t *testing.T) {
	h := newHarness(t)
	u := testsupport.NewUtility("weather")
	u.Intents = []testsupport.Result{{Err: utility.Refuse("unsupported", "no controls")}}
	h.register(t, u, utility.Settings{Interval: time.Hour})
	h.start(context.Background())
	h.want(t, 2)

	reply := h.sendIntent(t, "weather", map[string]any{
		"id": "t-2", "target": "x", "verb": "toggle",
	})
	h.stop()

	env := envelopeOf(t, reply)
	if env.Type != event.RefusedType() {
		t.Errorf("type = %q, want %q", env.Type, event.RefusedType())
	}
	if env.CorrelationID != "t-2" {
		t.Errorf("correlationid = %q", env.CorrelationID)
	}
	if reply.Retain {
		t.Error("refusal is retained")
	}

	data := decode[errorPayload](t, reply)
	if data.Retryable != nil {
		t.Errorf("refusal carries retryable: %v", data.Retryable)
	}
	if data.Utility != "weather" {
		t.Errorf("utility = %q, want weather", data.Utility)
	}
}

func TestIntentFailureUsesFailedType(t *testing.T) {
	h := newHarness(t)
	u := testsupport.NewUtility("weather")
	u.Intents = []testsupport.Result{{Err: utility.Fail("upstream_unavailable", "503", true)}}
	h.register(t, u, utility.Settings{Interval: time.Hour})
	h.start(context.Background())
	h.want(t, 2)

	reply := h.sendIntent(t, "weather", map[string]any{
		"id": "t-3", "target": "x", "verb": "on",
	})
	h.stop()

	env := envelopeOf(t, reply)
	if env.Type != event.FailedType() {
		t.Errorf("type = %q", env.Type)
	}

	data := decode[errorPayload](t, reply)
	if data.Retryable == nil || !*data.Retryable {
		t.Errorf("retryable = %v", data.Retryable)
	}
	if data.Utility != "weather" {
		t.Errorf("utility = %q, want weather", data.Utility)
	}

	// A failed tap must not mark the utility down for good.
	if _, ok := h.state.Failure("weather"); ok {
		t.Error("an intent failure was stored as a refresh failure")
	}
}

func TestIntentPanicBecomesAFailure(t *testing.T) {
	h := newHarness(t)
	u := panickingUtility{testsupport.NewUtility("weather")}
	if err := h.hub.Register("weather", "Test", u, utility.Settings{Interval: time.Hour}); err != nil {
		t.Fatalf("register: %v", err)
	}
	h.start(context.Background())
	h.want(t, 2)

	reply := h.sendIntent(t, "weather", map[string]any{
		"id": "t-4", "target": "x", "verb": "on",
	})
	h.stop()

	env := envelopeOf(t, reply)
	if env.Type != event.FailedType() {
		t.Fatalf("type = %q", env.Type)
	}

	data := decode[errorPayload](t, reply)
	if data.Code != "panic" {
		t.Errorf("code = %q, want panic", data.Code)
	}
}

// panickingUtility panics inside HandleIntent, to check the recovery path.
type panickingUtility struct {
	*testsupport.Utility
}

func (p panickingUtility) HandleIntent(context.Context, utility.Intent) (event.Payload, error) {
	panic("boom")
}

func TestMalformedIntentIsAnswered(t *testing.T) {
	cases := map[string]struct {
		typ     string
		data    string
		want    string
		utility string
	}{
		"unknown utility": {event.IntentType("calendar"), `{"id":"t","target":"a","verb":"b"}`, "unknown_utility", "calendar"},
		"bad payload":     {event.IntentType("weather"), `"not an intent"`, "bad_payload", "weather"},
		"missing target":  {event.IntentType("weather"), `{"id":"t","verb":"b"}`, "bad_request", "weather"},
		// A type that is not an intent names no utility, so the refusal cannot
		// either. The kiosk falls back to a screen-level report.
		"not an intent": {event.ConfigType(), `{}`, "bad_type", ""},
	}

	for name, tc := range cases {
		t.Run(name, func(t *testing.T) {
			h := newHarness(t)
			h.register(t, testsupport.NewUtility("weather"), utility.Settings{Interval: time.Hour})
			h.start(context.Background())
			h.want(t, 2)

			env := event.Envelope{
				SpecVersion:     event.SpecVersion,
				ID:              "m-200",
				Source:          "/kiosk/kitchen",
				Type:            tc.typ,
				Time:            h.clock.Now(),
				DataContentType: "application/json",
				Data:            json.RawMessage(tc.data),
			}
			payload, _ := json.Marshal(env)

			before := len(h.broker.Published())
			h.broker.Deliver(context.Background(), event.IntentSubscription, domain.Message{
				Topic: "kiosk/kitchen/intent", Payload: payload,
			})

			deadline := time.Now().Add(2 * time.Second)
			for len(h.broker.Published()) == before {
				if time.Now().After(deadline) {
					t.Fatal("refusal got no reply")
				}
				time.Sleep(time.Millisecond)
			}
			h.stop()

			reply := h.broker.Published()[before]
			data := decode[errorPayload](t, reply)
			if data.Code != tc.want {
				t.Errorf("code = %q, want %q", data.Code, tc.want)
			}
			if env := envelopeOf(t, reply); env.Type != event.RefusedType() {
				t.Errorf("type = %q", env.Type)
			}
			if data.Utility != tc.utility {
				t.Errorf("utility = %q, want %q", data.Utility, tc.utility)
			}
		})
	}
}

func TestOneDeadKioskDoesNotStopTheOthers(t *testing.T) {
	h := newHarness(t)
	h.hub = app.New(app.Params{
		Broker: h.broker,
		State:  h.state,
		Clock:  h.clock,
		IDs:    h.ids,
		Events: event.NewFactory(event.SourceHub, h.clock.Now, h.ids.NewID),
		Kiosks: []string{"broken", testKiosk},
	})
	h.broker.FailTopic = "kiosk/broken/config"
	h.register(t, testsupport.NewUtility("weather"), utility.Settings{Interval: time.Hour})
	h.start(context.Background())
	h.want(t, 2)
	h.stop()

	var sawKitchen bool
	for _, m := range h.broker.Published() {
		if m.Topic == "kiosk/kitchen/config" {
			sawKitchen = true
		}
	}
	if !sawKitchen {
		t.Error("a failing publish stopped the healthy kiosk")
	}
}

func TestConfigRepublishesOnItsTimer(t *testing.T) {
	h := newHarness(t)
	h.register(t, testsupport.NewUtility("weather"), utility.Settings{Interval: time.Hour})
	h.start(context.Background())
	h.want(t, 2)

	// One config at start, then none until the timer fires.
	h.clock.Advance(4 * time.Minute)
	time.Sleep(10 * time.Millisecond)
	countConfig(t, h.broker.Published(), 1)

	h.clock.Advance(2 * time.Minute)
	deadline := time.Now().Add(2 * time.Second)
	for countConfig(t, h.broker.Published(), 0) < 2 {
		if time.Now().After(deadline) {
			t.Fatal("config was not republished after 5 minutes")
		}
		time.Sleep(time.Millisecond)
	}
	h.stop()
}

func countConfig(t *testing.T, msgs []domain.Message, want int) int {
	t.Helper()

	seen := 0
	for _, m := range msgs {
		if env := envelopeOf(t, m); env.Type == event.ConfigType() {
			seen++
		}
	}

	if want > 0 && seen != want {
		t.Fatalf("config messages = %d, want %d", seen, want)
	}
	return seen
}
