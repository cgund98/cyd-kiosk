package state

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/event"

// ConfigPayload tells a kiosk which tiles to draw and in what order.
type ConfigPayload struct {
	Utilities []EnabledUtility `json:"utilities"`
}

// DetailType is the config event type.
func (ConfigPayload) DetailType() string { return event.TypePrefix + ".v1.config" }

// EnabledUtility is one entry in the config payload.
//
// Type names the utility's implementation, which is what a kiosk chooses a view
// from. Name is the key for state topics and the label the user chose, so it is
// free to differ from Type and the same Type can appear more than once.
type EnabledUtility struct {
	Type        string `json:"type"`
	Name        string `json:"name"`
	Title       string `json:"title"`
	StalenessMS int64  `json:"staleness_ms"`
}
