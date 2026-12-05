// Package memstate keeps state in memory. It is not a fake: retained MQTT
// messages are the durable copy, so the hub only needs the current value.
package memstate

import (
	"sync"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/state"
)

// Store is a map guarded by a mutex.
type Store struct {
	mu       sync.RWMutex
	records  map[string]state.Record
	failures map[string]state.Failure
}

// New returns an empty Store.
func New() *Store {
	return &Store{
		records:  make(map[string]state.Record),
		failures: make(map[string]state.Failure),
	}
}

// Set replaces the value and clears the failure.
func (s *Store) Set(rec state.Record) {
	s.mu.Lock()
	defer s.mu.Unlock()

	s.records[rec.Utility] = rec
	delete(s.failures, rec.Utility)
}

// SetFailure records a failure and keeps the last good record.
func (s *Store) SetFailure(f state.Failure) {
	s.mu.Lock()
	defer s.mu.Unlock()

	s.failures[f.Utility] = f
}

// Get returns the last good record for a utility.
func (s *Store) Get(utility string) (state.Record, bool) {
	s.mu.RLock()
	defer s.mu.RUnlock()

	rec, ok := s.records[utility]
	return rec, ok
}

// Failure returns the last failure for a utility.
func (s *Store) Failure(utility string) (state.Failure, bool) {
	s.mu.RLock()
	defer s.mu.RUnlock()

	f, ok := s.failures[utility]
	return f, ok
}
