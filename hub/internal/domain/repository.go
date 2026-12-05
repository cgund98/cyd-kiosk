package domain

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/state"

// StateRepository keeps the last value and the last failure per utility.
type StateRepository interface {
	// Set replaces the value and clears the failure.
	Set(rec state.Record)
	// SetFailure records a failure and keeps the last good record.
	SetFailure(f state.Failure)
	Get(utility string) (state.Record, bool)
	Failure(utility string) (state.Failure, bool)
}
