// Package mqttbroker is the domain.Broker adapter over the Paho MQTT client.
package mqttbroker

import (
	"context"
	"fmt"
	"log/slog"
	"sync"
	"time"

	mqtt "github.com/eclipse/paho.mqtt.golang"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
)

// Config is the broker block from the YAML file.
type Config struct {
	URL      string
	Username string
	Password string
	ClientID string
}

type subscription struct {
	filter string
	qos    byte
	handle domain.Handler
}

// Client owns the Paho client and the subscription list it replays on every
// connect.
type Client struct {
	mqtt   mqtt.Client
	logger *slog.Logger

	mu   sync.Mutex
	subs []subscription
	// baseCtx outlives the subscribe call, so delivered messages are not handed
	// a context that has already been cancelled.
	baseCtx context.Context
}

// New builds the client. It does not connect.
func New(cfg Config, logger *slog.Logger) *Client {
	clientID := cfg.ClientID
	if clientID == "" {
		clientID = "cyd-hub-" + randomSuffix()
	}

	c := &Client{logger: logger}

	opts := mqtt.NewClientOptions().
		AddBroker(cfg.URL).
		SetClientID(clientID).
		SetAutoReconnect(true).
		// A clean session stops the broker replaying intents the kiosk has
		// already timed out on.
		SetCleanSession(true).
		SetConnectRetry(true).
		SetOnConnectHandler(c.resubscribe)

	if cfg.Username != "" {
		opts.SetUsername(cfg.Username).SetPassword(cfg.Password)
	}

	c.mqtt = mqtt.NewClient(opts)
	return c
}

// Connect opens the connection and waits for it, bounded by ctx.
func (c *Client) Connect(ctx context.Context) error {
	if err := waitToken(ctx, c.mqtt.Connect()); err != nil {
		return fmt.Errorf("connect to broker: %w", err)
	}
	return nil
}

// Publish sends one message.
func (c *Client) Publish(ctx context.Context, m domain.Message) error {
	token := c.mqtt.Publish(m.Topic, m.QoS, m.Retain, m.Payload)
	if err := waitToken(ctx, token); err != nil {
		return fmt.Errorf("publish to %s: %w", m.Topic, err)
	}
	return nil
}

// Subscribe records the filter and applies it now and on every reconnect.
func (c *Client) Subscribe(ctx context.Context, filter string, qos byte, h domain.Handler) error {
	c.mu.Lock()
	if c.baseCtx == nil {
		c.baseCtx = ctx
	}
	c.subs = append(c.subs, subscription{filter: filter, qos: qos, handle: h})
	connected := c.mqtt.IsConnected()
	c.mu.Unlock()

	if !connected {
		return nil
	}

	return c.applySubscription(ctx, subscription{filter: filter, qos: qos, handle: h})
}

// Close disconnects.
func (c *Client) Close() error {
	c.mqtt.Disconnect(250)
	return nil
}

func (c *Client) resubscribe(mqtt.Client) {
	c.mu.Lock()
	subs := append([]subscription(nil), c.subs...)
	c.mu.Unlock()

	ctx, cancel := context.WithTimeout(context.Background(), 30*time.Second)
	defer cancel()

	for _, s := range subs {
		if err := c.applySubscription(ctx, s); err != nil {
			c.logger.Error("resubscribe failed", "filter", s.filter, "error", err)
		}
	}
}

func (c *Client) applySubscription(ctx context.Context, s subscription) error {
	c.mu.Lock()
	baseCtx := c.baseCtx
	c.mu.Unlock()
	if baseCtx == nil {
		baseCtx = ctx
	}

	handler := func(_ mqtt.Client, msg mqtt.Message) {
		s.handle(baseCtx, domain.Message{
			Topic:   msg.Topic(),
			Payload: append([]byte(nil), msg.Payload()...),
		})
	}

	if err := waitToken(ctx, c.mqtt.Subscribe(s.filter, s.qos, handler)); err != nil {
		return fmt.Errorf("subscribe to %s: %w", s.filter, err)
	}
	return nil
}

// waitToken waits for a Paho token, giving up when ctx is done. Paho tokens have
// no context support of their own.
func waitToken(ctx context.Context, token mqtt.Token) error {
	done := make(chan struct{})
	go func() {
		token.Wait()
		close(done)
	}()

	select {
	case <-done:
		return token.Error()
	case <-ctx.Done():
		return ctx.Err()
	}
}
