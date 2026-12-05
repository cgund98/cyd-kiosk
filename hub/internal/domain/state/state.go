// Package state holds what the hub remembers about each utility: the last value
// it confirmed, and the last thing that went wrong.
package state

import (
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
)

// Record is the last value the hub confirmed with an upstream service.
type Record struct {
	Utility    string
	Payload    event.Payload
	VerifiedAt time.Time
}

// Failure is the last refresh or intent error for a utility. A failure never
// clears the record, so a broken utility keeps showing its last good value.
type Failure struct {
	Utility   string
	Code      string
	Message   string
	Refused   bool
	Retryable bool
	At        time.Time
}
