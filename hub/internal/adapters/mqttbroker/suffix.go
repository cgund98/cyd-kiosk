package mqttbroker

import "crypto/rand"

const suffixAlphabet = "0123456789abcdef"

// randomSuffix returns eight random hex characters, so two hubs starting at once
// do not fight over one client id.
func randomSuffix() string {
	var b [4]byte
	_, _ = rand.Read(b[:])

	out := make([]byte, 8)
	for i, v := range b {
		out[i*2] = suffixAlphabet[v>>4]
		out[i*2+1] = suffixAlphabet[v&0x0f]
	}
	return string(out)
}
