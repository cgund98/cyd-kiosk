package weather_test

import (
	"net/http"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/weather"
)

// Every WMO code the Open-Meteo docs list, and the condition it must map to.
var wmoTable = map[int]string{
	0:  weather.ConditionClear,
	1:  weather.ConditionMainlyClear,
	2:  weather.ConditionMainlyClear,
	3:  weather.ConditionMainlyClear,
	45: weather.ConditionFog,
	48: weather.ConditionFog,
	51: weather.ConditionDrizzle,
	53: weather.ConditionDrizzle,
	55: weather.ConditionDrizzle,
	56: weather.ConditionDrizzle,
	57: weather.ConditionDrizzle,
	61: weather.ConditionRain,
	63: weather.ConditionRain,
	65: weather.ConditionRain,
	66: weather.ConditionHeavyRain,
	67: weather.ConditionHeavyRain,
	71: weather.ConditionSnow,
	73: weather.ConditionSnow,
	75: weather.ConditionSnow,
	77: weather.ConditionSnow,
	80: weather.ConditionShowers,
	81: weather.ConditionShowers,
	82: weather.ConditionShowers,
	85: weather.ConditionSnow,
	86: weather.ConditionSnow,
	95: weather.ConditionThunderstorm,
	96: weather.ConditionThunderstorm,
	97: weather.ConditionThunderstorm,
	99: weather.ConditionThunderstorm,
}

func TestWMOTable(t *testing.T) {
	for code, want := range wmoTable {
		body := response(code)

		w := newWithServer(t, func(rw http.ResponseWriter, _ *http.Request) {
			_, _ = rw.Write([]byte(body))
		})

		value, err := w.Refresh(t.Context())
		if err != nil {
			t.Fatalf("code %d: %v", code, err)
		}

		payload := value.(weather.WeatherStatePayload)
		if payload.Condition != want {
			t.Errorf("code %d = %q, want %q", code, payload.Condition, want)
		}
	}
}

// An undocumented code must not break the tile.
func TestUnknownCodeFallsBackToCloudy(t *testing.T) {
	w := newWithServer(t, func(rw http.ResponseWriter, _ *http.Request) {
		_, _ = rw.Write([]byte(response(123)))
	})

	value, err := w.Refresh(t.Context())
	if err != nil {
		t.Fatalf("Refresh: %v", err)
	}

	if got := value.(weather.WeatherStatePayload).Condition; got != weather.ConditionCloudy {
		t.Errorf("condition = %q, want %q", got, weather.ConditionCloudy)
	}
}

// response builds a minimal successful forecast body with one weather code.
func response(code int) string {
	return `{"current":{"time":"2026-01-01T00:00","temperature_2m":1,"weather_code":` +
		itoa(code) + `,"is_day":1},"daily":{"temperature_2m_max":[2],"temperature_2m_min":[0]}}`
}

func itoa(v int) string {
	if v == 0 {
		return "0"
	}

	var digits []byte
	for v > 0 {
		digits = append([]byte{byte('0' + v%10)}, digits...)
		v /= 10
	}
	return string(digits)
}
