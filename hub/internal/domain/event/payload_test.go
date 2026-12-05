package event_test

import (
	"encoding/json"
	"strings"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
)

// testPayload stands in for a real one: the factory only needs a type and
// something to serialize.
type testPayload struct {
	DetailTypeName string
	Body           string
}

func (p testPayload) DetailType() string { return p.DetailTypeName }

func (p testPayload) MarshalJSON() ([]byte, error) {
	return json.Marshal(map[string]string{"body": p.Body})
}

func TestFactoryUsesThePayloadType(t *testing.T) {
	env, err := fixedFactory().New(testPayload{
		DetailTypeName: event.Namespace + ".state.calendar",
	})
	if err != nil {
		t.Fatalf("New: %v", err)
	}

	if env.Type != event.Namespace+".state.calendar" {
		t.Errorf("type = %q", env.Type)
	}
	if string(env.Data) != `{"body":""}` {
		t.Errorf("data = %s", env.Data)
	}
}

// foreignPayload claims a type outside the fixed prefix.
type foreignPayload struct{}

func (foreignPayload) DetailType() string { return "org.example.something" }

func (foreignPayload) MarshalJSON() ([]byte, error) { return []byte(`{}`), nil }

func TestFactoryRejectsAForeignType(t *testing.T) {
	_, err := fixedFactory().New(foreignPayload{})
	if err == nil {
		t.Fatal("a payload with a foreign type was published")
	}
	if !strings.Contains(err.Error(), "not one of ours") {
		t.Errorf("error = %v", err)
	}
}

// brokenPayload cannot be serialized.
type brokenPayload struct{}

func (brokenPayload) DetailType() string { return event.Namespace + ".config" }

func (brokenPayload) MarshalJSON() ([]byte, error) { return nil, errAlways }

var errAlways = &marshalError{}

type marshalError struct{}

func (*marshalError) Error() string { return "cannot marshal" }

func TestFactoryReportsAMarshalFailure(t *testing.T) {
	_, err := fixedFactory().New(brokenPayload{})
	if err == nil {
		t.Fatal("a payload that cannot be serialized was accepted")
	}
	if !strings.Contains(err.Error(), "cannot marshal") {
		t.Errorf("error = %v", err)
	}
}
