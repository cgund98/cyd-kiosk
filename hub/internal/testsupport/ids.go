package testsupport

import (
	"fmt"
	"sync"
)

// IDs returns m-1, m-2, ... so tests can assert on exact ids.
type IDs struct {
	mu   sync.Mutex
	next int
	// Sleep, when set, runs before each id is returned. Tests use it to widen a
	// window rather than to test timing.
	Sleep func()
}

// NewIDs returns a counter starting at 1.
func NewIDs() *IDs { return &IDs{} }

// NewID returns the next id.
func (i *IDs) NewID() string {
	if i.Sleep != nil {
		i.Sleep()
	}

	i.mu.Lock()
	defer i.mu.Unlock()

	i.next++
	return fmt.Sprintf("m-%d", i.next)
}
