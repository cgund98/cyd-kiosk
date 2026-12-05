package weather

import "github.com/cgund98/cyd-kiosk/hub/internal/domain/event"

// WeatherStatePayload is the weather tile. Temperatures are celsius to one decimal,
// rounded here so the wire value and the drawn value are the same string.
type WeatherStatePayload struct {
	TemperatureC float64 `json:"temperature_c"`
	HighC        float64 `json:"high_c"`
	LowC         float64 `json:"low_c"`
	Condition    string  `json:"condition"`
	IsDay        bool    `json:"is_day"`
}

// DetailType is the state event type for this payload.
func (WeatherStatePayload) DetailType() string {
	return event.TypePrefix + ".v1.state.weather"
}
