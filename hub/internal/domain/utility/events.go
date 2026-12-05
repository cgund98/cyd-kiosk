package utility

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/event"

// FailedPayload is an intent the hub accepted and could not carry out, or a refresh
// that failed.
//
// Utility names the tile the failure belongs to, so the kiosk can mark that one
// tile instead of raising a screen-level report. It is empty only when the hub
// could not tell, which is an intent whose type it refused before parsing the
// utility name.
type FailedPayload struct {
	Code      string `json:"code"`
	Message   string `json:"message"`
	Retryable bool   `json:"retryable"`
	Utility   string `json:"utility,omitempty"`
}

// DetailType is the failure event type.
func (FailedPayload) DetailType() string { return event.TypePrefix + ".v1.error.failed" }

// RefusedPayload is an intent the hub would not accept.
//
// Utility is the utility the intent named, when the hub got far enough to read
// it. A message whose envelope never parsed has none.
type RefusedPayload struct {
	Code    string `json:"code"`
	Message string `json:"message"`
	Utility string `json:"utility,omitempty"`
}

// DetailType is the refusal event type.
func (RefusedPayload) DetailType() string { return event.TypePrefix + ".v1.error.refused" }
