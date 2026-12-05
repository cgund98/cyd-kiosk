package app

import (
	"context"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// heartbeat ticks immediately, then every Interval. A tick refreshes only when a
// poll is due, and publishes from the store every time.
func (h *Hub) heartbeat(ctx context.Context, u *unit) {
	for {
		h.tick(ctx, u)

		select {
		case <-ctx.Done():
			return
		case <-h.p.Clock.After(u.settings.Interval):
		}
	}
}

func (h *Hub) tick(ctx context.Context, u *unit) {
	now := h.p.Clock.Now()

	if h.dueForPoll(u, now) {
		h.refresh(ctx, u, now)
	}

	h.publishCurrent(ctx, u, now)
}

// dueForPoll claims the poll slot for this tick. Poll of zero means every tick.
func (h *Hub) dueForPoll(u *unit, now time.Time) bool {
	u.mu.Lock()
	defer u.mu.Unlock()

	if u.polled && now.Sub(u.lastPoll) < u.settings.Poll {
		return false
	}

	u.polled = true
	u.lastPoll = now
	return true
}

// refresh calls upstream and updates the store. It holds no lock across the call,
// so a slow service cannot block a tap.
func (h *Hub) refresh(ctx context.Context, u *unit, now time.Time) {
	callCtx, cancel := context.WithTimeout(ctx, refreshTimeout)
	defer cancel()

	value, err := u.utility.Refresh(callCtx)
	if err != nil {
		h.p.State.SetFailure(failureFor(u.name, err, now))
		return
	}

	h.p.State.Set(state.Record{Utility: u.name, Payload: value, VerifiedAt: now})
}

// publishCurrent sends whatever the store currently holds for this utility. The
// per-utility lock keeps publish order the same as store order.
func (h *Hub) publishCurrent(ctx context.Context, u *unit, now time.Time) {
	u.mu.Lock()
	defer u.mu.Unlock()

	if failure, ok := h.p.State.Failure(u.name); ok {
		h.publishFailure(ctx, failure, "")
		return
	}

	record, ok := h.p.State.Get(u.name)
	if !ok {
		return
	}

	h.publishState(ctx, record, now, "")
}

// failureFor classifies an error into a stored failure.
func failureFor(name string, err error, now time.Time) state.Failure {
	classified := utility.Classify(err)

	return state.Failure{
		Utility:   name,
		Code:      classified.Code,
		Message:   classified.Message,
		Refused:   classified.Refused,
		Retryable: classified.Retryable,
		At:        now,
	}
}
