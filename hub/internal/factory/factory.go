package factory

import (
	"errors"
	"fmt"
	"os"
	"sort"
	"strings"

	"go.yaml.in/yaml/v3"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// Registration binds a YAML type to a constructor. The constructor decodes its
// own options block.
type Registration struct {
	Type string
	New  func(options []byte) (utility.Utility, error)
}

// Factory builds the utilities named in a Config.
type Factory struct {
	regs map[string]Registration
}

// New returns a Factory over the given registrations. Later registrations of the
// same type replace earlier ones.
func New(regs ...Registration) *Factory {
	f := &Factory{regs: make(map[string]Registration, len(regs))}
	for _, r := range regs {
		f.regs[r.Type] = r
	}
	return f
}

// Built is one utility with its type, name, title, and settings resolved.
//
// Type is what the kiosk picks a view from, so it has to travel with the name:
// name is a label the user chooses, and two utilities of the same type share it.
type Built struct {
	Type     string
	Name     string
	Title    string
	Utility  utility.Utility
	Settings utility.Settings
}

// Load reads the file, expands ${VAR}, decodes it strictly, and validates it.
func Load(path string) (Config, error) {
	raw, err := os.ReadFile(path)
	if err != nil {
		return Config{}, fmt.Errorf("read config: %w", err)
	}

	expanded, err := expand(string(raw))
	if err != nil {
		return Config{}, fmt.Errorf("read config: %w", err)
	}

	decoder := yaml.NewDecoder(strings.NewReader(expanded))
	decoder.KnownFields(true)

	var cfg Config
	if err := decoder.Decode(&cfg); err != nil {
		return Config{}, fmt.Errorf("parse config: %w", err)
	}

	if err := cfg.validate(); err != nil {
		return Config{}, fmt.Errorf("config: %w", err)
	}

	return cfg, nil
}

// Build walks the utility list, rejects what it cannot build, and returns the
// utilities in file order with their durations merged over their defaults.
func (f *Factory) Build(cfg Config) ([]Built, error) {
	seen := make(map[string]bool, len(cfg.Utilities))
	built := make([]Built, 0, len(cfg.Utilities))

	for i, entry := range cfg.Utilities {
		reg, ok := f.regs[entry.Type]
		if !ok {
			return nil, fmt.Errorf("utilities[%d]: unknown type %q (known: %s)",
				i, entry.Type, strings.Join(f.knownTypes(), ", "))
		}

		name := entry.Name
		if name == "" {
			name = entry.Type
		}
		if !event.ValidUtility(name) {
			return nil, fmt.Errorf("utilities[%d]: name %q must match [a-z][a-z0-9_]*", i, name)
		}
		if seen[name] {
			return nil, fmt.Errorf("utilities[%d]: duplicate name %q", i, name)
		}
		seen[name] = true

		options, err := optionsBytes(entry.Options)
		if err != nil {
			return nil, fmt.Errorf("utilities[%d] (%s): %w", i, name, err)
		}

		u, err := reg.New(options)
		if err != nil {
			return nil, fmt.Errorf("utilities[%d] (%s): %w", i, name, err)
		}

		settings, err := resolve(entry, u.Defaults())
		if err != nil {
			return nil, fmt.Errorf("utilities[%d] (%s): %w", i, name, err)
		}

		title := entry.Title
		if title == "" {
			title = name
		}

		built = append(built, Built{
			Type:     entry.Type,
			Name:     name,
			Title:    title,
			Utility:  u,
			Settings: settings,
		})
	}

	return built, nil
}

// resolve merges the optional durations over the utility defaults and validates
// the result.
func resolve(entry Entry, defaults utility.Settings) (utility.Settings, error) {
	s := defaults

	if entry.Interval != nil {
		s.Interval = entry.Interval.Duration
	}
	if entry.Poll != nil {
		s.Poll = entry.Poll.Duration
	}
	if entry.Staleness != nil {
		s.Staleness = entry.Staleness.Duration
	}

	switch {
	case s.Interval <= 0:
		return utility.Settings{}, errors.New("interval: must be greater than zero")
	case s.Poll < 0:
		return utility.Settings{}, errors.New("poll: must not be negative")
	case s.Staleness < 0:
		return utility.Settings{}, errors.New("staleness: must not be negative")
	}

	return s, nil
}

func optionsBytes(node yaml.Node) ([]byte, error) {
	if node.Kind == 0 {
		return nil, nil
	}

	raw, err := yaml.Marshal(&node)
	if err != nil {
		return nil, fmt.Errorf("options: %w", err)
	}

	return raw, nil
}

func (f *Factory) knownTypes() []string {
	types := make([]string, 0, len(f.regs))
	for name := range f.regs {
		types = append(types, name)
	}
	sort.Strings(types)
	return types
}
