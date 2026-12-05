// Package testsupport holds fakes so app and adapter tests need no socket and no
// sleep. Nothing here ships in the binary.
package testsupport

import (
	"context"
	"sync"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain"
)

// Published is one recorded publish.
type Published struct {
	Message domain.Message
}

// Broker records publishes and lets a test deliver inbound messages.
type Broker struct {
	mu        sync.Mutex
	published []domain.Message
	handlers  map[string]domain.Handler

	// FailTopic makes Publish fail for one topic, to test that one broken kiosk
	// does not stop the others.
	FailTopic string
}

// NewBroker returns an empty recording broker.
func NewBroker() *Broker {
	return &Broker{handlers: make(map[string]domain.Handler)}
}

// Publish records the message, or fails if the topic is marked broken.
func (b *Broker) Publish(_ context.Context, m domain.Message) error {
	b.mu.Lock()
	defer b.mu.Unlock()

	if b.FailTopic != "" && m.Topic == b.FailTopic {
		return context.DeadlineExceeded
	}

	b.published = append(b.published, m)
	return nil
}

// Subscribe records a handler by filter.
func (b *Broker) Subscribe(_ context.Context, filter string, _ byte, h domain.Handler) error {
	b.mu.Lock()
	defer b.mu.Unlock()

	b.handlers[filter] = h
	return nil
}

// Close does nothing.
func (b *Broker) Close() error { return nil }

// Deliver feeds a message to the handler registered for filter.
func (b *Broker) Deliver(ctx context.Context, filter string, m domain.Message) bool {
	b.mu.Lock()
	h, ok := b.handlers[filter]
	b.mu.Unlock()

	if !ok {
		return false
	}

	h(ctx, m)
	return true
}

// Published returns everything published so far.
func (b *Broker) Published() []domain.Message {
	b.mu.Lock()
	defer b.mu.Unlock()

	return append([]domain.Message(nil), b.published...)
}

// Reset forgets the recorded publishes.
func (b *Broker) Reset() {
	b.mu.Lock()
	defer b.mu.Unlock()

	b.published = nil
}
