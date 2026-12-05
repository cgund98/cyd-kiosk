// Package utility holds what a utility adapter is and the types it hands back to
// the hub: its settings, the intents it accepts, and the failures it can raise.
package utility

import (
	"context"
	"errors"
	"fmt"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
)

// Utility is one upstream service. It is the seam a new adapter plugs into: the
// hub knows only this, so a new service is a new implementation and nothing else.
type Utility interface {
	Name() string
	Defaults() Settings
	Refresh(ctx context.Context) (event.Payload, error)
	HandleIntent(ctx context.Context, in Intent) (event.Payload, error)
}

// Describer is the optional report of a utility's own non-sensitive settings, for
// the startup log. It must never return a credential, a token, or a full URL with
// a password in it.
type Describer interface {
	Describe() map[string]any
}

// Streamer is the optional push path. The hub starts it when a utility implements
// it and treats every emit as a freshly verified value.
type Streamer interface {
	Start(ctx context.Context, emit func(event.Payload)) error
}

// Settings is how often a utility republishes and how often it asks upstream.
type Settings struct {
	// Interval is the heartbeat: how often the kiosk hears from this utility.
	Interval time.Duration
	// Poll is how often the hub calls upstream. Zero means every heartbeat.
	Poll time.Duration
	// Staleness is the age at which the kiosk counts the tile as stale.
	Staleness time.Duration
}

// Intent is a request from the kiosk, and also the inbound payload shape. The
// kiosk id is filled from the topic, which is why it is not in the JSON.
type Intent struct {
	KioskID string `json:"-"`
	ID      string `json:"id"`
	Target  string `json:"target"`
	Verb    string `json:"verb"`
}

// Failure is a classified error. Refused means the hub would not accept the
// intent; otherwise it accepted it and could not carry it out.
type Failure struct {
	Code      string
	Message   string
	Retryable bool
	Refused   bool
}

// Error implements error.
func (f *Failure) Error() string {
	return fmt.Sprintf("%s: %s", f.Code, f.Message)
}

// Refuse reports an intent the utility will not accept.
func Refuse(code, message string) error {
	return &Failure{Code: code, Message: message, Refused: true}
}

// Fail reports an accepted request the utility could not carry out. A utility
// with no basis for deciding sets retryable false, which is the safe default.
func Fail(code, message string, retryable bool) error {
	return &Failure{Code: code, Message: message, Retryable: retryable}
}

// Classify turns any error into a Failure. Anything that is not already a
// Failure becomes a non-retryable internal failure, because only the utility
// knows whether its own errors heal.
func Classify(err error) Failure {
	var f *Failure
	if errors.As(err, &f) {
		return *f
	}
	return Failure{Code: "internal", Message: err.Error()}
}
