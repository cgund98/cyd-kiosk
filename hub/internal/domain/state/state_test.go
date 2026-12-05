package state_test

import (
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/memstate"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
	"github.com/cgund98/cyd-kiosk/hub/internal/testsupport"
)

func TestFailureKeepsLastGoodValue(t *testing.T) {
	store := memstate.New()

	store.Set(state.Record{Utility: "weather", Payload: testsupport.FakePayload{Value: 12}})
	store.SetFailure(state.Failure{Utility: "weather", Code: "network", Retryable: true})

	rec, ok := store.Get("weather")
	if !ok {
		t.Fatal("record was cleared by a failure")
	}
	if rec.Payload == nil {
		t.Error("payload was cleared")
	}

	if _, ok := store.Failure("weather"); !ok {
		t.Error("failure was not recorded")
	}
}

func TestSuccessClearsFailure(t *testing.T) {
	store := memstate.New()

	store.SetFailure(state.Failure{Utility: "weather", Code: "network"})
	store.Set(state.Record{Utility: "weather", Payload: testsupport.FakePayload{}})

	if _, ok := store.Failure("weather"); ok {
		t.Error("failure survived a success")
	}
}

func TestConcurrentAccess(t *testing.T) {
	store := memstate.New()
	done := make(chan struct{})

	for range 8 {
		go func() {
			defer func() { done <- struct{}{} }()
			for range 100 {
				store.Set(state.Record{Utility: "weather", Payload: testsupport.FakePayload{}})
				store.SetFailure(state.Failure{Utility: "weather", Code: "network"})
				_, _ = store.Get("weather")
				_, _ = store.Failure("weather")
			}
		}()
	}

	for range 8 {
		<-done
	}
}
