// Package domain declares the vocabulary of the hub: the interfaces it depends on
// and the types they mention. It has no IO and no logger.
package domain

import "context"

// Message is one publish.
type Message struct {
	Topic   string
	Payload []byte
	Retain  bool
	QoS     byte
}

// Handler receives one inbound message. It must not block for long.
type Handler func(ctx context.Context, m Message)

// Broker is the transport. Reconnect and resubscribe are the adapter business.
type Broker interface {
	Publish(ctx context.Context, m Message) error
	Subscribe(ctx context.Context, filter string, qos byte, h Handler) error
	Close() error
}
