// Package event defines the CloudEvent envelope, the type names, the topics, and
// the payloads the hub itself puts on the wire. It is the only package that
// knows the message format.
package event

import (
	"encoding/json"
	"fmt"
	"time"
)

const (
	// SpecVersion is the CloudEvents version every message claims.
	SpecVersion = "1.0"

	// TypePrefix is the root of every event type. It is a constant, not a
	// setting: two ends that disagree about it cannot talk.
	TypePrefix = "cyd-desk"

	// TypeVersion is the protocol version, the second segment of every type.
	TypeVersion = "v1"

	// SourceHub is the CloudEvents source for events the hub publishes.
	SourceHub = "/hub"

	dataContentType = "application/json"
)

// Envelope is the structured-mode JSON form of a CloudEvent. Five standard
// attributes, the content type, and two extensions. Everything else is payload.
type Envelope struct {
	SpecVersion     string          `json:"specversion"`
	ID              string          `json:"id"`
	Source          string          `json:"source"`
	Type            string          `json:"type"`
	Time            time.Time       `json:"time"`
	DataContentType string          `json:"datacontenttype"`
	CorrelationID   string          `json:"correlationid,omitempty"`
	Age             *int64          `json:"age,omitempty"`
	Data            json.RawMessage `json:"data"`
}

// Factory builds envelopes from a fixed source, a clock, and an id source.
type Factory struct {
	source string
	now    func() time.Time
	newID  func() string
}

// NewFactory returns a Factory. Both functions are injected so tests can pin
// time and ids.
func NewFactory(source string, now func() time.Time, newID func() string) *Factory {
	return &Factory{source: source, now: now, newID: newID}
}

// New builds an envelope around a payload. The payload names its own type, which is
// checked against the fixed prefix so a payload from another producer cannot be
// published under this protocol.
func (f *Factory) New(payload Payload) (Envelope, error) {
	typ := payload.DetailType()
	if kind, _, ok := ParseType(typ); !ok || kind == KindUnknown {
		return Envelope{}, fmt.Errorf("payload type %q is not one of ours", typ)
	}

	raw, err := json.Marshal(payload)
	if err != nil {
		return Envelope{}, fmt.Errorf("marshal %s: %w", typ, err)
	}

	return Envelope{
		SpecVersion:     SpecVersion,
		ID:              f.newID(),
		Source:          f.source,
		Type:            typ,
		Time:            f.now().UTC(),
		DataContentType: dataContentType,
		Data:            raw,
	}, nil
}

// WithAge sets the age extension: whole milliseconds since the hub last
// confirmed the value with the upstream service. Negative values clamp to zero.
func (e Envelope) WithAge(age time.Duration) Envelope {
	ms := age.Milliseconds()
	if ms < 0 {
		ms = 0
	}
	e.Age = &ms
	return e
}

// WithCorrelation ties a reply to the intent id it answers.
func (e Envelope) WithCorrelation(id string) Envelope {
	e.CorrelationID = id
	return e
}
