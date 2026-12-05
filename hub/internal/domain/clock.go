package domain

import "time"

// Clock is the hub time source. After lets a test drive the heartbeat without
// sleeping.
type Clock interface {
	Now() time.Time
	After(d time.Duration) <-chan time.Time
}
