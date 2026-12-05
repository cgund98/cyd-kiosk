package domain

// IDSource makes a unique id for each message.
type IDSource interface {
	NewID() string
}
