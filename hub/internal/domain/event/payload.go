package event

// Payload is one message body. A payload is a plain struct that names its own
// CloudEvent type, and the factory serializes it into the data attribute.
type Payload interface {
	DetailType() string
}
