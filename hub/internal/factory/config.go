// Package factory owns the YAML config format and the table of utility types. It
// turns a file into running utilities with their settings resolved. It imports
// no adapter.
package factory

import (
	"errors"
	"fmt"
	"net/url"
	"regexp"
	"strings"

	"go.yaml.in/yaml/v3"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
)

// Config is the whole file.
type Config struct {
	Broker    Broker   `yaml:"broker"`
	Kiosks    []string `yaml:"kiosks"`
	Utilities []Entry  `yaml:"utilities"`
}

// Broker is how the hub reaches the broker.
type Broker struct {
	URL      string `yaml:"url"`
	Username string `yaml:"username"`
	Password string `yaml:"password"`
	ClientID string `yaml:"client_id"`
}

// Entry is one utility in the list. The three durations are pointers so unset
// stays distinct from zero, which matters for poll.
type Entry struct {
	Type      string    `yaml:"type"`
	Name      string    `yaml:"name"`
	Title     string    `yaml:"title"`
	Interval  *Duration `yaml:"interval"`
	Poll      *Duration `yaml:"poll"`
	Staleness *Duration `yaml:"staleness"`
	Options   yaml.Node `yaml:"options"`
}

var envPattern = regexp.MustCompile(`\$\{([A-Za-z_][A-Za-z0-9_]*)\}`)

var brokerSchemes = map[string]bool{
	"tcp": true,
	"ssl": true,
	"ws":  true,
	"wss": true,
}

func (c Config) validate() error {
	if err := c.Broker.validate(); err != nil {
		return err
	}

	if len(c.Kiosks) == 0 {
		return errors.New("kiosks: at least one kiosk id is required")
	}

	seen := make(map[string]bool, len(c.Kiosks))
	for i, id := range c.Kiosks {
		if !event.ValidKioskID(id) {
			return fmt.Errorf("kiosks[%d]: %q must match [A-Za-z0-9_-]+", i, id)
		}
		if seen[id] {
			return fmt.Errorf("kiosks[%d]: duplicate kiosk id %q", i, id)
		}
		seen[id] = true
	}

	return nil
}

func (b Broker) validate() error {
	if strings.TrimSpace(b.URL) == "" {
		return errors.New("broker.url: required")
	}

	parsed, err := url.Parse(b.URL)
	if err != nil {
		return fmt.Errorf("broker.url: %q is not a URL", b.URL)
	}
	if !brokerSchemes[parsed.Scheme] {
		return fmt.Errorf("broker.url: scheme %q is not one of tcp, ssl, ws, wss", parsed.Scheme)
	}

	if (b.Username == "") != (b.Password == "") {
		return errors.New("broker: username and password must be set together")
	}

	return nil
}

// expand replaces ${VAR} with the environment value, and fails on an unset
// variable rather than substituting an empty string. Comment lines are left alone,
// so a comment can mention ${VAR} without the hub looking for it.
func expand(in string) (string, error) {
	var missing string

	lines := strings.Split(in, "\n")
	for i, line := range lines {
		if strings.HasPrefix(strings.TrimSpace(line), "#") {
			continue
		}

		lines[i] = envPattern.ReplaceAllStringFunc(line, func(match string) string {
			name := envPattern.FindStringSubmatch(match)[1]
			value, ok := lookupEnv(name)
			if !ok && missing == "" {
				missing = name
			}
			return value
		})
	}

	if missing != "" {
		return "", fmt.Errorf("environment variable %s is not set", missing)
	}

	return strings.Join(lines, "\n"), nil
}
