package testsupport

import (
	"context"
	"sync"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// Result is one scripted refresh or intent outcome.
type Result struct {
	Value event.Payload
	Err   error
}

// Utility is a scripted utility.Utility.
type Utility struct {
	mu sync.Mutex

	name string
	// Refreshes is a queue of results. The last one repeats when the queue runs
	// out, which keeps a long test short.
	Refreshes []Result
	// Intents is a queue of results for HandleIntent.
	Intents []Result

	refreshed  int
	handled    int
	lastIntent utility.Intent
}

// NewUtility returns a utility with one repeating successful refresh.
func NewUtility(name string, refreshes ...Result) *Utility {
	if len(refreshes) == 0 {
		refreshes = []Result{{Value: FakePayload{Value: map[string]string{"ok": "yes"}}}}
	}

	return &Utility{name: name, Refreshes: refreshes}
}

// Name returns the utility name.
func (u *Utility) Name() string { return u.name }

// Defaults returns zero settings so merge behaviour is easy to assert.
func (u *Utility) Defaults() utility.Settings { return utility.Settings{} }

// Refresh pops the next scripted result.
func (u *Utility) Refresh(context.Context) (event.Payload, error) {
	u.mu.Lock()
	defer u.mu.Unlock()

	index := u.refreshed
	u.refreshed++

	if len(u.Refreshes) == 0 {
		return nil, nil
	}
	if index >= len(u.Refreshes) {
		index = len(u.Refreshes) - 1
	}

	result := u.Refreshes[index]
	return result.Value, result.Err
}

// HandleIntent pops the next scripted intent result and records the intent.
func (u *Utility) HandleIntent(_ context.Context, in utility.Intent) (event.Payload, error) {
	u.mu.Lock()
	defer u.mu.Unlock()

	u.lastIntent = in
	index := u.handled
	u.handled++

	if len(u.Intents) == 0 {
		return FakePayload{Value: map[string]string{"ok": "yes"}}, nil
	}
	if index >= len(u.Intents) {
		index = len(u.Intents) - 1
	}

	result := u.Intents[index]
	return result.Value, result.Err
}

// RefreshesCount returns how many refreshes ran.
func (u *Utility) RefreshesCount() int {
	u.mu.Lock()
	defer u.mu.Unlock()

	return u.refreshed
}

// LastIntent returns the last intent it was given.
func (u *Utility) LastIntent() utility.Intent {
	u.mu.Lock()
	defer u.mu.Unlock()

	return u.lastIntent
}
