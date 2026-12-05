package weather_test

import (
	"context"
	"errors"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/weather"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

func options(t *testing.T, body string) []byte {
	t.Helper()
	return []byte(body)
}

func newWithServer(t *testing.T, handler http.HandlerFunc) *weather.Weather {
	t.Helper()

	server := httptest.NewServer(handler)
	t.Cleanup(server.Close)

	lat, lon := 51.4545, -2.5879
	w, err := weather.New(weather.Options{
		Latitude:  &lat,
		Longitude: &lon,
		BaseURL:   server.URL + "/v1/forecast",
	}, server.Client())
	if err != nil {
		t.Fatalf("New: %v", err)
	}
	return w
}

func fixture(t *testing.T, name string) []byte {
	t.Helper()

	path := filepath.Join("..", "..", "..", "..", "fixtures", "weather", name)
	raw, err := os.ReadFile(path)
	if err != nil {
		t.Fatalf("read fixture %s: %v", name, err)
	}
	return raw
}

func TestDefaults(t *testing.T) {
	lat, lon := 0.0, 0.0
	w, err := weather.New(weather.Options{Latitude: &lat, Longitude: &lon}, nil)
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	defaults := w.Defaults()
	if defaults.Poll != 10*time.Minute {
		t.Errorf("poll = %v", defaults.Poll)
	}
	if defaults.Interval != 30*time.Second {
		t.Errorf("interval = %v", defaults.Interval)
	}
	if defaults.Staleness <= defaults.Poll {
		t.Errorf("staleness %v is not longer than poll %v", defaults.Staleness, defaults.Poll)
	}
}

func TestOptionsAreStrict(t *testing.T) {
	cases := map[string]string{
		"unknown key":      "latitude: 1\nlongitude: 2\nlongtitude: 3\n",
		"missing lat":      "longitude: 2\n",
		"missing lon":      "latitude: 1\n",
		"lat out of range": "latitude: 91\nlongitude: 2\n",
		"lon out of range": "latitude: 1\nlongitude: 181\n",
	}

	for name, body := range cases {
		if _, err := weather.FromOptions(options(t, body), nil); err == nil {
			t.Errorf("%s: accepted", name)
		}
	}
}

func TestOptionsValid(t *testing.T) {
	w, err := weather.FromOptions(options(t, "latitude: 51.5\nlongitude: -2.6\n"), nil)
	if err != nil {
		t.Fatalf("FromOptions: %v", err)
	}
	if w.Name() != "weather" {
		t.Errorf("name = %q", w.Name())
	}
}

func TestRequestCarriesTheRightQuery(t *testing.T) {
	var got string

	w := newWithServer(t, func(rw http.ResponseWriter, r *http.Request) {
		got = r.URL.RawQuery
		_, _ = rw.Write(fixture(t, "clear-day.json"))
	})

	if _, err := w.Refresh(context.Background()); err != nil {
		t.Fatalf("Refresh: %v", err)
	}

	for _, want := range []string{
		"latitude=51.4545",
		"longitude=-2.5879",
		"current=temperature_2m%2Cweather_code%2Cis_day",
		"daily=temperature_2m_max%2Ctemperature_2m_min",
		"forecast_days=1",
		"timezone=auto",
		"temperature_unit=celsius",
	} {
		if !contains(got, want) {
			t.Errorf("query %q lacks %q", got, want)
		}
	}
}

func contains(haystack, needle string) bool {
	return len(needle) == 0 || (len(haystack) >= len(needle) && indexOf(haystack, needle) >= 0)
}

func indexOf(haystack, needle string) int {
	for i := 0; i+len(needle) <= len(haystack); i++ {
		if haystack[i:i+len(needle)] == needle {
			return i
		}
	}
	return -1
}

func TestDecodesCapturedResponses(t *testing.T) {
	cases := []struct {
		fixture   string
		temp      float64
		high      float64
		low       float64
		condition string
		isDay     bool
	}{
		{"clear-day.json", 18.4, 21.3, 11.4, weather.ConditionClear, true},
		{"overcast-night.json", 11.5, 12.9, 9.9, weather.ConditionMainlyClear, false},
	}

	for _, tc := range cases {
		t.Run(tc.fixture, func(t *testing.T) {
			w := newWithServer(t, func(rw http.ResponseWriter, _ *http.Request) {
				_, _ = rw.Write(fixture(t, tc.fixture))
			})

			value, err := w.Refresh(context.Background())
			if err != nil {
				t.Fatalf("Refresh: %v", err)
			}

			payload, ok := value.(weather.WeatherStatePayload)
			if !ok {
				t.Fatalf("payload type = %T", value)
			}

			if payload.TemperatureC != tc.temp {
				t.Errorf("temperature = %v, want %v", payload.TemperatureC, tc.temp)
			}
			if payload.HighC != tc.high {
				t.Errorf("high = %v, want %v", payload.HighC, tc.high)
			}
			if payload.LowC != tc.low {
				t.Errorf("low = %v, want %v", payload.LowC, tc.low)
			}
			if payload.Condition != tc.condition {
				t.Errorf("condition = %q, want %q", payload.Condition, tc.condition)
			}
			if payload.IsDay != tc.isDay {
				t.Errorf("is_day = %v, want %v", payload.IsDay, tc.isDay)
			}
		})
	}
}

func TestFailureMapping(t *testing.T) {
	cases := []struct {
		name      string
		status    int
		body      string
		code      string
		retryable bool
	}{
		{"rate limited", http.StatusTooManyRequests, `{}`, "rate_limited", true},
		{"server error", http.StatusServiceUnavailable, `{}`, "upstream_unavailable", true},
		{"bad request", http.StatusBadRequest, `{"error":true,"reason":"bad coord"}`, "bad_request", false},
		{"other status", http.StatusForbidden, `{}`, "http_status", false},
		{"bad json", http.StatusOK, `not json`, "bad_response", false},
		{"empty current", http.StatusOK, `{"daily":{"temperature_2m_max":[1],"temperature_2m_min":[0]}}`, "bad_response", false},
		{"empty daily", http.StatusOK, `{"current":{"time":"2026-01-01T00:00"}}`, "bad_response", false},
	}

	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			w := newWithServer(t, func(rw http.ResponseWriter, _ *http.Request) {
				rw.WriteHeader(tc.status)
				_, _ = rw.Write([]byte(tc.body))
			})

			_, err := w.Refresh(context.Background())
			if err == nil {
				t.Fatal("Refresh succeeded")
			}

			classified := utility.Classify(err)
			if classified.Code != tc.code {
				t.Errorf("code = %q, want %q", classified.Code, tc.code)
			}
			if classified.Retryable != tc.retryable {
				t.Errorf("retryable = %v, want %v", classified.Retryable, tc.retryable)
			}
			if classified.Refused {
				t.Error("a refresh failure was marked refused")
			}
		})
	}
}

func TestNetworkFailureIsRetryable(t *testing.T) {
	lat, lon := 1.0, 2.0
	w, err := weather.New(weather.Options{
		Latitude:  &lat,
		Longitude: &lon,
		BaseURL:   "http://127.0.0.1:1/v1/forecast",
	}, &http.Client{Timeout: 100 * time.Millisecond})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	_, err = w.Refresh(context.Background())
	if err == nil {
		t.Fatal("Refresh succeeded against a dead port")
	}

	classified := utility.Classify(err)
	if classified.Code != "network" || !classified.Retryable {
		t.Errorf("classified = %+v", classified)
	}
	if errors.Is(err, context.Canceled) {
		t.Error("unexpected cancellation")
	}
}

func TestIntentsAreRefused(t *testing.T) {
	lat, lon := 1.0, 2.0
	w, err := weather.New(weather.Options{Latitude: &lat, Longitude: &lon}, nil)
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	_, err = w.HandleIntent(context.Background(), utility.Intent{ID: "t", Target: "x", Verb: "on"})
	if err == nil {
		t.Fatal("weather accepted an intent")
	}

	classified := utility.Classify(err)
	if !classified.Refused || classified.Code != "unsupported" {
		t.Errorf("classified = %+v", classified)
	}
}

// Describe carries the location and never a credential. Weather has none, but the
// shape matters for adapters that do, so this pins what it returns.
func TestDescribe(t *testing.T) {
	lat, lon := 51.4545, -2.5879
	w, err := weather.New(weather.Options{Latitude: &lat, Longitude: &lon}, nil)
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	described := w.Describe()
	if described["latitude"] != lat {
		t.Errorf("latitude = %v", described["latitude"])
	}
	if described["longitude"] != lon {
		t.Errorf("longitude = %v", described["longitude"])
	}
	// The public default is noise in a log; only an override is worth printing.
	if _, ok := described["base_url"]; ok {
		t.Error("base_url appears when it is the default")
	}
}

func TestDescribeShowsABaseURLOverride(t *testing.T) {
	lat, lon := 1.0, 2.0
	w, err := weather.New(weather.Options{
		Latitude:  &lat,
		Longitude: &lon,
		BaseURL:   "http://mirror.local/v1/forecast",
	}, nil)
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	if w.Describe()["base_url"] != "http://mirror.local/v1/forecast" {
		t.Errorf("base_url = %v", w.Describe()["base_url"])
	}
}
