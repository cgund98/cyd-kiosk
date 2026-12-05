// Package systemclock is the real time source.
package systemclock

import "time"

// Clock reads the wall clock.
type Clock struct{}

// New returns a Clock.
func New() *Clock { return &Clock{} }

// Now is time.Now.
func (Clock) Now() time.Time { return time.Now() }

// After is time.After. There is one live timer per utility.
func (Clock) After(d time.Duration) <-chan time.Time { return time.After(d) }
