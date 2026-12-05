// Package weather is the weather utility. It reads the Open-Meteo forecast API,
// which needs no credential, and offers no controls.
package weather

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"math"
	"net/http"
	"net/url"
	"strconv"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

const (
	// Name is the utility name: the state topic segment and the store key.
	Name = "weather"

	defaultTimeout = 10 * time.Second

	// maxBody caps a response. The payload is a few hundred bytes.
	maxBody = 64 << 10
)

// Weather is the utility.
type Weather struct {
	lat     float64
	lon     float64
	baseURL string
	client  *http.Client
}

// Name returns the utility name.
func (w *Weather) Name() string { return Name }

// AdapterType returns the adapter type, which is also the YAML `type`. It is a
// separate name from event.Payload.DetailType, which returns a CloudEvent type.
func (w *Weather) AdapterType() string { return Name }

// Describe reports the location the tile reads. Coordinates are not a secret, and
// they are the first thing to check when a tile shows the wrong city.
func (w *Weather) Describe() map[string]any {
	described := map[string]any{
		"latitude":  w.lat,
		"longitude": w.lon,
	}
	if w.baseURL != defaultBaseURL {
		described["base_url"] = w.baseURL
	}
	return described
}

// Defaults is the poll cadence this service deserves: model data changes hourly
// at best, so ten minutes is generous and costs 144 calls a day.
func (w *Weather) Defaults() utility.Settings {
	return utility.Settings{
		Interval:  30 * time.Second,
		Poll:      10 * time.Minute,
		Staleness: 30 * time.Minute,
	}
}

// HandleIntent refuses everything: the tile has no controls. It still answers,
// because a silent hub looks like a dead one.
func (w *Weather) HandleIntent(context.Context, utility.Intent) (event.Payload, error) {
	return nil, utility.Refuse("unsupported", "the weather tile has no controls")
}

// Refresh asks Open-Meteo for current conditions and today at a glance.
func (w *Weather) Refresh(ctx context.Context) (event.Payload, error) {
	endpoint, err := w.endpoint()
	if err != nil {
		return nil, err
	}

	req, err := http.NewRequestWithContext(ctx, http.MethodGet, endpoint, nil)
	if err != nil {
		return nil, utility.Fail("bad_request", err.Error(), false)
	}
	req.Header.Set("User-Agent", "cyd-kiosk-hub")

	resp, err := w.client.Do(req)
	if err != nil {
		return nil, utility.Fail("network", err.Error(), true)
	}
	defer func() { _ = resp.Body.Close() }()

	body, err := io.ReadAll(io.LimitReader(resp.Body, maxBody))
	if err != nil {
		return nil, utility.Fail("network", err.Error(), true)
	}

	if err := statusError(resp.StatusCode, body); err != nil {
		return nil, err
	}

	var decoded apiResponse
	if err := json.Unmarshal(body, &decoded); err != nil {
		return nil, utility.Fail("bad_response", "response is not valid JSON", false)
	}

	return decoded.payload()
}

// endpoint builds the request URL. timezone=auto is required when daily values
// are asked for, and it also lines the daily arrays up with the local day.
func (w *Weather) endpoint() (string, error) {
	parsed, err := url.Parse(w.baseURL)
	if err != nil {
		return "", utility.Fail("bad_request", "base_url is not a URL", false)
	}

	query := parsed.Query()
	query.Set("latitude", strconv.FormatFloat(w.lat, 'f', -1, 64))
	query.Set("longitude", strconv.FormatFloat(w.lon, 'f', -1, 64))
	query.Set("current", "temperature_2m,weather_code,is_day")
	query.Set("daily", "temperature_2m_max,temperature_2m_min")
	query.Set("forecast_days", "1")
	query.Set("timezone", "auto")
	query.Set("temperature_unit", "celsius")
	parsed.RawQuery = query.Encode()

	return parsed.String(), nil
}

// statusError turns a non-200 response into a classified failure. Nothing retries
// here: the next poll is the retry.
func statusError(status int, body []byte) error {
	switch {
	case status == http.StatusOK:
		return nil
	case status == http.StatusTooManyRequests:
		return utility.Fail("rate_limited", "Open-Meteo rate limit reached", true)
	case status >= 500:
		return utility.Fail("upstream_unavailable", fmt.Sprintf("Open-Meteo returned %d", status), true)
	case status == http.StatusBadRequest:
		return utility.Fail("bad_request", apiReason(body), false)
	default:
		return utility.Fail("http_status", fmt.Sprintf("Open-Meteo returned %d", status), false)
	}
}

// apiReason reads the reason field the API puts on a 400.
func apiReason(body []byte) string {
	var decoded struct {
		Reason string `json:"reason"`
	}
	if err := json.Unmarshal(body, &decoded); err == nil && decoded.Reason != "" {
		return decoded.Reason
	}
	return "Open-Meteo rejected the request"
}

// apiResponse is the subset of the forecast response the tile needs.
type apiResponse struct {
	Current struct {
		Time        string  `json:"time"`
		Temperature float64 `json:"temperature_2m"`
		WeatherCode int     `json:"weather_code"`
		IsDay       int     `json:"is_day"`
	} `json:"current"`
	Daily struct {
		Max []float64 `json:"temperature_2m_max"`
		Min []float64 `json:"temperature_2m_min"`
	} `json:"daily"`
}

func (r apiResponse) payload() (WeatherStatePayload, error) {
	if r.Current.Time == "" {
		return WeatherStatePayload{}, utility.Fail("bad_response", "response has no current conditions", false)
	}
	if len(r.Daily.Max) == 0 || len(r.Daily.Min) == 0 {
		return WeatherStatePayload{}, utility.Fail("bad_response", "response has no daily values", false)
	}

	return WeatherStatePayload{
		TemperatureC: round1(r.Current.Temperature),
		HighC:        round1(r.Daily.Max[0]),
		LowC:         round1(r.Daily.Min[0]),
		Condition:    condition(r.Current.WeatherCode),
		IsDay:        r.Current.IsDay == 1,
	}, nil
}

func round1(v float64) float64 {
	return math.Round(v*10) / 10
}
