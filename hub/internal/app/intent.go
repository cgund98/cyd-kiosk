package app

import (
	"context"
	"encoding/json"
	"fmt"
	"runtime/debug"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

const (
	intentQueueSize = 16
	intentWorkers   = 4
	// intentTimeout bounds a handler. The kiosk gives up at 5 s, so a later answer
	// is dropped there; the hub still has to bound the goroutine.
	intentTimeout = 15 * time.Second
)

// job is one accepted intent waiting for a worker.
type job struct {
	kioskID string
	unit    *unit
	intent  utility.Intent
}

// dispatch decodes an intent and either queues it or answers with a refusal. Every
// intent that parses gets an answer: a silent hub is indistinguishable from a dead
// one.
func (h *Hub) dispatch(ctx context.Context, message domain.Message) {
	kioskID, ok := event.ParseIntentTopic(message.Topic)
	if !ok {
		h.p.Logger.Warn("dropped message on an unexpected topic", "topic", message.Topic)
		return
	}

	var env event.Envelope
	if err := json.Unmarshal(message.Payload, &env); err != nil {
		h.refuse(ctx, kioskID, "", "", "bad_envelope", "message is not a CloudEvent")
		return
	}

	if env.SpecVersion != event.SpecVersion {
		h.refuse(ctx, kioskID, env.ID, "", "bad_envelope",
			fmt.Sprintf("specversion %q is not %q", env.SpecVersion, event.SpecVersion))
		return
	}

	kind, name, ok := event.ParseType(env.Type)
	if !ok || kind != event.KindIntent {
		h.refuse(ctx, kioskID, env.ID, "", "bad_type", fmt.Sprintf("type %q is not an intent", env.Type))
		return
	}

	registered, ok := h.byName[name]
	if !ok {
		h.refuse(ctx, kioskID, env.ID, name, "unknown_utility",
			fmt.Sprintf("utility %q is not configured", name))
		return
	}

	var intent utility.Intent
	if err := json.Unmarshal(env.Data, &intent); err != nil {
		h.refuse(ctx, kioskID, env.ID, name, "bad_payload", "intent payload is not valid JSON")
		return
	}

	intent.KioskID = kioskID
	if intent.ID == "" {
		intent.ID = env.ID
	}
	if intent.Target == "" || intent.Verb == "" {
		h.refuse(ctx, kioskID, intent.ID, name, "bad_request", "target and verb are required")
		return
	}

	select {
	case h.queue <- job{kioskID: kioskID, unit: registered, intent: intent}:
	default:
		h.refuse(ctx, kioskID, intent.ID, name, "busy", "the hub is handling too many intents")
	}
}

// startWorkers runs the intent workers. They stop when ctx is cancelled.
func (h *Hub) startWorkers(ctx context.Context) {
	for range intentWorkers {
		go func() {
			for {
				select {
				case <-ctx.Done():
					return
				case next := <-h.queue:
					h.handleIntent(ctx, next)
				}
			}
		}()
	}
}

// handleIntent runs one intent with a panic guard, and answers it one way or the
// other.
func (h *Hub) handleIntent(ctx context.Context, next job) {
	defer func() {
		if recovered := recover(); recovered != nil {
			h.p.Logger.Error("intent handler panicked",
				"utility", next.unit.name, "panic", recovered, "stack", string(debug.Stack()))
			h.fail(ctx, next, utility.Failure{Code: "panic", Message: "the utility panicked"})
		}
	}()

	callCtx, cancel := context.WithTimeout(ctx, intentTimeout)
	defer cancel()

	value, err := next.unit.utility.HandleIntent(callCtx, next.intent)
	if err != nil {
		h.answerError(ctx, next, utility.Classify(err))
		return
	}

	now := h.p.Clock.Now()

	next.unit.mu.Lock()
	defer next.unit.mu.Unlock()

	h.p.State.Set(state.Record{Utility: next.unit.name, Payload: value, VerifiedAt: now})

	record, ok := h.p.State.Get(next.unit.name)
	if !ok {
		return
	}
	h.publishState(ctx, record, now, next.intent.ID)
}

// answerError turns a classified error into the right event type.
func (h *Hub) answerError(ctx context.Context, next job, failure utility.Failure) {
	if failure.Refused {
		h.publishFailureTo(ctx, next.kioskID, state.Failure{
			Utility: next.unit.name,
			Code:    failure.Code,
			Message: failure.Message,
			Refused: true,
		}, next.intent.ID)
		return
	}

	h.fail(ctx, next, failure)
}

// fail answers an accepted intent the hub could not carry out. It does not touch
// the refresh failure: the next heartbeat decides whether the utility is down, so
// one failed tap cannot hold a tile failed until a restart.
func (h *Hub) fail(ctx context.Context, next job, failure utility.Failure) {
	h.publishFailureTo(ctx, next.kioskID, state.Failure{
		Utility:   next.unit.name,
		Code:      failure.Code,
		Message:   failure.Message,
		Retryable: failure.Retryable,
	}, next.intent.ID)
}

// refuse answers an intent the hub would not accept. name is the utility the intent
// named, and it is empty for a message the hub could not read that far into: the
// kiosk needs it to know which tile to mark.
func (h *Hub) refuse(ctx context.Context, kioskID, correlationID, name, code, message string) {
	h.publishFailureTo(ctx, kioskID, state.Failure{
		Utility: name,
		Code:    code,
		Message: message,
		Refused: true,
	}, correlationID)
}
