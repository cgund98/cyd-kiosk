package mqttbroker_test

import (
	"context"
	"io"
	"log/slog"
	"os"
	"testing"
	"time"

	"github.com/cgund98/cyd-kiosk/hub/internal/adapters/mqttbroker"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
)

func quietLogger() *slog.Logger {
	return slog.New(slog.NewTextHandler(io.Discard, nil))
}

// The integration test needs a real broker. Set MQTT_TEST_URL to run it, for
// example tcp://localhost:1883.
func TestPublishAndSubscribe(t *testing.T) {
	url := os.Getenv("MQTT_TEST_URL")
	if url == "" {
		t.Skip("MQTT_TEST_URL is not set")
	}

	ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()

	publisher := mqttbroker.New(mqttbroker.Config{URL: url}, quietLogger())
	if err := publisher.Connect(ctx); err != nil {
		t.Fatalf("connect: %v", err)
	}
	defer func() { _ = publisher.Close() }()

	subscriber := mqttbroker.New(mqttbroker.Config{URL: url}, quietLogger())
	if err := subscriber.Connect(ctx); err != nil {
		t.Fatalf("connect: %v", err)
	}
	defer func() { _ = subscriber.Close() }()

	received := make(chan domain.Message, 1)

	if err := subscriber.Subscribe(ctx, "cyd-kiosk-test/#", 1, func(_ context.Context, m domain.Message) {
		select {
		case received <- m:
		default:
		}
	}); err != nil {
		t.Fatalf("subscribe: %v", err)
	}

	topic := "cyd-kiosk-test/" + time.Now().Format("150405.000000")

	if err := publisher.Publish(ctx, domain.Message{
		Topic:   topic,
		Payload: []byte(`{"hello":"world"}`),
		QoS:     1,
	}); err != nil {
		t.Fatalf("publish: %v", err)
	}

	select {
	case got := <-received:
		if got.Topic != topic {
			t.Errorf("topic = %q, want %q", got.Topic, topic)
		}
		if string(got.Payload) != `{"hello":"world"}` {
			t.Errorf("payload = %s", got.Payload)
		}
	case <-time.After(5 * time.Second):
		t.Fatal("no message received")
	}
}

func TestClientIDDefault(t *testing.T) {
	// No broker needed: the client is constructed, not connected.
	client := mqttbroker.New(mqttbroker.Config{URL: "tcp://127.0.0.1:1"}, quietLogger())
	if client == nil {
		t.Fatal("New returned nil")
	}
	_ = client.Close()
}
