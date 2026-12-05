package app

import (
	"context"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
)

// configData is the enabled-utilities payload: what exists, in draw order, with
// the staleness each tile needs.
func (h *Hub) configData() state.ConfigPayload {
	utilities := make([]state.EnabledUtility, 0, len(h.units))

	for _, u := range h.units {
		utilities = append(utilities, state.EnabledUtility{
			Type:        u.typ,
			Name:        u.name,
			Title:       u.title,
			StalenessMS: u.settings.Staleness.Milliseconds(),
		})
	}

	return state.ConfigPayload{Utilities: utilities}
}

// publishConfig sends the config event to every kiosk, retained. It is published
// before the first heartbeat so a kiosk knows the layout before the tiles.
func (h *Hub) publishConfig(ctx context.Context) {
	env, err := h.p.Events.New(h.configData())
	if err != nil {
		h.p.Logger.Error("build config event", "error", err)
		return
	}

	h.publishToKiosks(ctx, env, event.ConfigTopic, true)
}

// republishConfig repeats the config event on its own timer. The list cannot
// change without a restart, so it is never recomputed.
func (h *Hub) republishConfig(ctx context.Context) {
	for {
		select {
		case <-ctx.Done():
			return
		case <-h.p.Clock.After(configInterval):
			h.publishConfig(ctx)
		}
	}
}
