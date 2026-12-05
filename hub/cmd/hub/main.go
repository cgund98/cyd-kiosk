// Command hub owns every credential and every outbound API call, and publishes
// state to the kiosks over MQTT.
package main

import (
	"context"
	"fmt"
	"net/http"
	"os"
	"os/signal"
	"syscall"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/memstate"
	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/mqttbroker"
	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/systemclock"
	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/uuidsource"
	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/weather"
	"github.com/cgund98/cyd-kiosk/hub/internal/app"
	"github.com/cgund98/cyd-kiosk/hub/internal/config"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
	"github.com/cgund98/cyd-kiosk/hub/internal/factory"
	"github.com/cgund98/cyd-kiosk/hub/internal/observability/logging"
)

// httpTimeout bounds every upstream call, including the weather poll.
const httpTimeout = 10 * time.Second

func main() {
	if err := run(); err != nil {
		logging.Logger.Error("hub stopped", "error", err)
		os.Exit(1)
	}
}

func run() error {
	cfg, err := config.LoadConfig()
	if err != nil {
		return err
	}

	// The file is read before anything touches the network, so a bad config never
	// shows up as a half-open connection.
	file, err := factory.Load(cfg.ConfigFile)
	if err != nil {
		return err
	}

	httpClient := &http.Client{Timeout: httpTimeout}
	weather := factory.Registration{
		Type: weather.Name,
		New: func(options []byte) (utility.Utility, error) {
			return weather.FromOptions(options, httpClient)
		},
	}

	built, err := factory.New(weather).Build(file)
	if err != nil {
		return err
	}

	clock := systemclock.New()
	ids := uuidsource.New()

	ctx, stop := signal.NotifyContext(context.Background(), syscall.SIGINT, syscall.SIGTERM)
	defer stop()

	broker := mqttbroker.New(mqttbroker.Config{
		URL:      file.Broker.URL,
		Username: file.Broker.Username,
		Password: file.Broker.Password,
		ClientID: file.Broker.ClientID,
	}, logging.Logger)

	if err := broker.Connect(ctx); err != nil {
		return err
	}
	defer func() { _ = broker.Close() }()

	hub := app.New(app.Params{
		Broker: broker,
		State:  memstate.New(),
		Clock:  clock,
		IDs:    ids,
		Events: event.NewFactory(event.SourceHub, clock.Now, ids.NewID),
		Kiosks: file.Kiosks,
		Logger: logging.Logger,
	})

	for _, utility := range built {
		if err := hub.Register(utility.Name, utility.Title, utility.Utility, utility.Settings); err != nil {
			return fmt.Errorf("register %s: %w", utility.Name, err)
		}
	}

	return hub.Run(ctx)
}
