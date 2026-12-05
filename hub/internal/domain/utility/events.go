package utility

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/event"

// FailedPayload is an intent the hub accepted and could not carry out, or a refresh
// that failed.
type FailedPayload struct {
	Code      string `json:"code"`
	Message   string `json:"message"`
	Retryable bool   `json:"retryable"`
}

// DetailType is the failure event type.
func (FailedPayload) DetailType() string { return event.TypePrefix + ".v1.error.failed" }

// RefusedPayload is an intent the hub would not accept.
type RefusedPayload struct {
	Code    string `json:"code"`
	Message string `json:"message"`
}

// DetailType is the refusal event type.
func (RefusedPayload) DetailType() string { return event.TypePrefix + ".v1.error.refused" }
