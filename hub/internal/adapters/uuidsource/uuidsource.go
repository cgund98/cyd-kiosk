// Package uuidsource makes random UUIDv4 strings for message ids.
package uuidsource

import (
	"crypto/rand"
	"encoding/hex"
)

// Source makes random ids.
type Source struct{}

// New returns a Source.
func New() *Source { return &Source{} }

// NewID returns a UUIDv4 string. crypto/rand.Read never fails, so there is no
// error path to report.
func (Source) NewID() string {
	var b [16]byte
	_, _ = rand.Read(b[:])

	b[6] = b[6]&0x0f | 0x40 // version 4
	b[8] = b[8]&0x3f | 0x80 // variant 10

	var out [36]byte
	hex.Encode(out[0:8], b[0:4])
	out[8] = '-'
	hex.Encode(out[9:13], b[4:6])
	out[13] = '-'
	hex.Encode(out[14:18], b[6:8])
	out[18] = '-'
	hex.Encode(out[19:23], b[8:10])
	out[23] = '-'
	hex.Encode(out[24:36], b[10:16])

	return string(out[:])
}
