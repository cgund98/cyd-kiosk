package weather

// Conditions are the ten values the tile can draw. The API sends a WMO number,
// and its docs say to map it on the client, which here means the hub.
const (
	ConditionClear        = "clear"
	ConditionMainlyClear  = "mainly_clear"
	ConditionCloudy       = "cloudy"
	ConditionFog          = "fog"
	ConditionDrizzle      = "drizzle"
	ConditionRain         = "rain"
	ConditionHeavyRain    = "heavy_rain"
	ConditionShowers      = "showers"
	ConditionThunderstorm = "thunderstorm"
	ConditionSnow         = "snow"
)

// condition maps a WMO weather code to a condition. Ranges follow the table in
// the Open-Meteo docs: 0-3, 45-48, 51-57, 61-67, 71-77, 80-82, 85-86, 95-99.
// An unknown code is cloudy, so a code the service adds later cannot break the
// tile.
func condition(code int) string {
	switch {
	case code == 0:
		return ConditionClear
	case code >= 1 && code <= 3:
		return ConditionMainlyClear
	case code == 45 || code == 48:
		return ConditionFog
	case code >= 51 && code <= 57:
		return ConditionDrizzle
	case code >= 61 && code <= 65:
		return ConditionRain
	case code == 66 || code == 67:
		return ConditionHeavyRain
	case code >= 71 && code <= 77:
		return ConditionSnow
	case code >= 80 && code <= 82:
		return ConditionShowers
	case code == 85 || code == 86:
		return ConditionSnow
	case code == 95 || code == 96 || code == 97 || code == 99:
		return ConditionThunderstorm
	default:
		return ConditionCloudy
	}
}
