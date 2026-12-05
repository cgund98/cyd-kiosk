package weather

import (
	"errors"
	"fmt"
	"net/http"
	"strings"

	"go.yaml.in/yaml/v3"
)

// defaultBaseURL is the public forecast endpoint. It needs no API key.
const defaultBaseURL = "https://api.open-meteo.com/v1/forecast"

// Options is the adapter options block. Latitude and Longitude are pointers so a
// missing value is an error instead of a location in the Gulf of Guinea.
type Options struct {
	Latitude  *float64 `yaml:"latitude"`
	Longitude *float64 `yaml:"longitude"`
	BaseURL   string   `yaml:"base_url"`
}

// FromOptions decodes the options block strictly and builds the utility.
func FromOptions(options []byte, client *http.Client) (*Weather, error) {
	opts := Options{}

	if len(options) > 0 {
		decoder := yaml.NewDecoder(strings.NewReader(string(options)))
		decoder.KnownFields(true)
		if err := decoder.Decode(&opts); err != nil {
			return nil, fmt.Errorf("options: %w", err)
		}
	}

	return New(opts, client)
}

// New validates the options and returns the utility.
func New(opts Options, client *http.Client) (*Weather, error) {
	if opts.Latitude == nil {
		return nil, errors.New("options: latitude is required")
	}
	if opts.Longitude == nil {
		return nil, errors.New("options: longitude is required")
	}
	if *opts.Latitude < -90 || *opts.Latitude > 90 {
		return nil, fmt.Errorf("options: latitude %v is outside -90 to 90", *opts.Latitude)
	}
	if *opts.Longitude < -180 || *opts.Longitude > 180 {
		return nil, fmt.Errorf("options: longitude %v is outside -180 to 180", *opts.Longitude)
	}

	baseURL := opts.BaseURL
	if baseURL == "" {
		baseURL = defaultBaseURL
	}
	if client == nil {
		client = &http.Client{Timeout: defaultTimeout}
	}

	return &Weather{lat: *opts.Latitude, lon: *opts.Longitude, baseURL: baseURL, client: client}, nil
}
