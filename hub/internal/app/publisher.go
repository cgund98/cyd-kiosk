package app

import (
	"context"
	"encoding/json"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// publishState sends a retained state event to every kiosk with an honest age.
// State is shared, so every kiosk gets it whether or not it asked.
func (h *Hub) publishState(ctx context.Context, record state.Record, now time.Time, correlationID string) {
	env, err := h.p.Events.New(record.Payload)
	if err != nil {
		h.p.Logger.Error("build state event", "utility", record.Utility, "error", err)
		return
	}

	env = env.WithAge(now.Sub(record.VerifiedAt))
	if correlationID != "" {
		env = env.WithCorrelation(correlationID)
	}

	h.publishToKiosks(ctx, env, func(kioskID string) string {
		return event.StateTopic(kioskID, record.Utility)
	}, true)
}

// publishFailure sends a heartbeat failure to every kiosk, because each tile needs
// to know its utility is down.
func (h *Hub) publishFailure(ctx context.Context, failure state.Failure, correlationID string) {
	env, err := failureEvent(h.p.Events, failure, correlationID)
	if err != nil {
		h.p.Logger.Error("build error event", "utility", failure.Utility, "error", err)
		return
	}

	h.publishToKiosks(ctx, env, event.EventTopic, false)
}

// publishFailureTo answers one intent, on the kiosk that asked. Another kiosk
// should not be told about a tap it did not make.
func (h *Hub) publishFailureTo(ctx context.Context, kioskID string, failure state.Failure, correlationID string) {
	env, err := failureEvent(h.p.Events, failure, correlationID)
	if err != nil {
		h.p.Logger.Error("build error event", "utility", failure.Utility, "error", err)
		return
	}

	payload, err := json.Marshal(env)
	if err != nil {
		h.p.Logger.Error("marshal error event", "error", err)
		return
	}

	message := domain.Message{
		Topic:   event.EventTopic(kioskID),
		Payload: payload,
		QoS:     qos,
	}

	if err := h.p.Broker.Publish(ctx, message); err != nil {
		h.p.Logger.Warn("publish failed", "topic", message.Topic, "error", err)
	}
}

// failureEvent builds an error envelope. The type separates a refusal from an
// upstream failure, and only a failure carries retryable.
func failureEvent(factory *event.Factory, failure state.Failure, correlationID string) (event.Envelope, error) {
	var payload event.Payload
	if failure.Refused {
		payload = utility.RefusedPayload{
			Code:    failure.Code,
			Message: failure.Message,
			Utility: failure.Utility,
		}
	} else {
		payload = utility.FailedPayload{
			Code:      failure.Code,
			Message:   failure.Message,
			Retryable: failure.Retryable,
			Utility:   failure.Utility,
		}
	}

	env, err := factory.New(payload)
	if err != nil {
		return event.Envelope{}, err
	}
	if correlationID != "" {
		env = env.WithCorrelation(correlationID)
	}

	return env, nil
}

// publishToKiosks builds one payload and writes it to each kiosk topic. A failed
// publish to one kiosk is logged and the rest continue.
func (h *Hub) publishToKiosks(ctx context.Context, env event.Envelope, topic func(string) string, retain bool) {
	payload, err := json.Marshal(env)
	if err != nil {
		h.p.Logger.Error("marshal event", "type", env.Type, "error", err)
		return
	}

	for _, kioskID := range h.p.Kiosks {
		message := domain.Message{
			Topic:   topic(kioskID),
			Payload: payload,
			Retain:  retain,
			QoS:     qos,
		}

		if err := h.p.Broker.Publish(ctx, message); err != nil {
			h.p.Logger.Warn("publish failed", "topic", message.Topic, "error", err)
		}
	}
}
