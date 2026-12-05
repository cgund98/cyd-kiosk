package testsupport

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/event"

// FakePayload is a stand-in state payload with a fixed type.
type FakePayload struct {
	Value any
}

// DetailType is a state event type for a made-up utility.
func (FakePayload) DetailType() string {
	return event.TypePrefix + ".v1.state.fake"
}
