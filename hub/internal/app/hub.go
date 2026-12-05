// Package app is the hub use-case layer. It runs the registered utilities,
// publishes state and errors on a heartbeat, answers intents, and announces which
// utilities exist. It depends on domain interfaces, never on adapters.
package app

import (
	"context"
	"fmt"
	"log/slog"
	"sort"
	"sync"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

const (
	// refreshTimeout bounds one upstream call.
	refreshTimeout = 30 * time.Second
	// configInterval is how often the enabled-utilities event is republished.
	configInterval = 5 * time.Minute
	// qos is used for every publish and subscription.
	qos = 1
)

// Params is everything the hub needs, all resolved.
type Params struct {
	Broker domain.Broker
	State  domain.StateRepository
	Clock  domain.Clock
	IDs    domain.IDSource
	Events *event.Factory
	Kiosks []string
	Logger *slog.Logger
}

// unit is one registered utility with its own publish lock and poll clock.
//
// typ is the implementation's type, which a kiosk picks a view from; name is the
// instance the user configured. They differ whenever config overrides name, which
// is what lets one implementation run twice.
type unit struct {
	typ      string
	name     string
	title    string
	utility  utility.Utility
	settings utility.Settings

	mu       sync.Mutex
	lastPoll time.Time
	polled   bool
}

// Hub runs the utilities.
type Hub struct {
	p      Params
	units  []*unit
	byName map[string]*unit
	queue  chan job
}

// New returns a Hub.
func New(p Params) *Hub {
	if p.Logger == nil {
		p.Logger = slog.Default()
	}

	return &Hub{
		p:      p,
		byName: make(map[string]*unit),
		queue:  make(chan job, intentQueueSize),
	}
}

// Register adds a utility. The name, title, and settings are resolved by the
// factory, so the hub does no merging of its own. A utility that is never
// registered never runs.
func (h *Hub) Register(name, title string, u utility.Utility, s utility.Settings) error {
	if !event.ValidUtility(name) {
		return fmt.Errorf("utility name %q must match [a-z][a-z0-9_]*", name)
	}
	if _, exists := h.byName[name]; exists {
		return fmt.Errorf("utility %q is registered twice", name)
	}

	// Utility.Name is the implementation's type, not the configured instance name:
	// a weather utility reports "weather" whatever the YAML calls it.
	registered := &unit{typ: u.Name(), name: name, title: title, utility: u, settings: s}
	h.units = append(h.units, registered)
	h.byName[name] = registered

	return nil
}

// Run subscribes to intents, publishes the enabled-utilities event, and starts one
// loop per utility. It returns when ctx is cancelled.
func (h *Hub) Run(ctx context.Context) error {
	if err := h.p.Broker.Subscribe(ctx, event.IntentSubscription, qos, h.dispatch); err != nil {
		return fmt.Errorf("subscribe to intents: %w", err)
	}

	h.startWorkers(ctx)
	h.publishConfig(ctx)

	go h.republishConfig(ctx)

	for _, u := range h.units {
		go h.heartbeat(ctx, u)
	}

	h.logStartup()

	<-ctx.Done()
	return nil
}

// logStartup reports what the hub is about to do: every utility with its resolved
// cadence and its own non-sensitive settings, and the kiosks it will publish to.
// Nothing here may carry a credential; a broker password never reaches this.
func (h *Hub) logStartup() {
	names := make([]string, 0, len(h.units))
	for _, u := range h.units {
		names = append(names, u.name)
	}

	h.p.Logger.Info("hub started",
		"utilities", len(h.units),
		"utility_names", names,
		"kiosks", h.p.Kiosks,
	)

	for _, u := range h.units {
		attributes := []any{
			"utility", u.name,
			"title", u.title,
			"type", adapterType(u.utility),
			"interval", u.settings.Interval.String(),
			"poll", pollLabel(u.settings),
			"staleness", u.settings.Staleness.String(),
		}

		if describer, ok := u.utility.(utility.Describer); ok {
			attributes = append(attributes, "options", slog.GroupValue(optionAttrs(describer.Describe())...))
		}

		h.p.Logger.Info("utility enabled", attributes...)
	}

	if len(h.units) == 0 {
		h.p.Logger.Warn("no utilities are configured, so no state will be published")
	}
}

// optionAttrs sorts the describe map so one startup produces the same log twice.
func optionAttrs(options map[string]any) []slog.Attr {
	keys := make([]string, 0, len(options))
	for key := range options {
		keys = append(keys, key)
	}
	sort.Strings(keys)

	attributes := make([]slog.Attr, 0, len(keys))
	for _, key := range keys {
		attributes = append(attributes, slog.Any(key, options[key]))
	}
	return attributes
}

// pollLabel says what a poll of zero means, which is otherwise invisible in a
// log where every other cadence is a duration.
func pollLabel(s utility.Settings) string {
	if s.Poll == 0 {
		return "every interval"
	}
	return s.Poll.String()
}

// adapterType reports the adapter behind a utility, for a log line that separates a
// configured name from the code that serves it. A utility that does not report one
// is logged under its name.
func adapterType(u utility.Utility) string {
	if named, ok := u.(interface{ AdapterType() string }); ok {
		return named.AdapterType()
	}
	return u.Name()
}
