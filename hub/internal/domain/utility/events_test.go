package utility_test

import (
	"encoding/json"
	"strings"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/event"
	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// The two error kinds are separate structs, so they cannot be confused on the wire.
// The payload and the type builder must agree, or a publish carries a type the
// inbound parser will not accept.
func TestErrorPayloadTypes(t *testing.T) {
	if got, want := (utility.FailedPayload{}).DetailType(), event.FailedType(); got != want {
		t.Errorf("failed type = %q, want %q", got, want)
	}
	if got, want := (utility.RefusedPayload{}).DetailType(), event.RefusedType(); got != want {
		t.Errorf("refused type = %q, want %q", got, want)
	}
}

// Only a failure carries retryable: whether it heals itself is a property of the
// service.
func TestRetryableOnlyOnFailure(t *testing.T) {
	failed, err := json.Marshal(utility.FailedPayload{
		Code: "upstream_unavailable", Message: "503", Retryable: true,
	})
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}

	refused, err := json.Marshal(utility.RefusedPayload{
		Code: "unsupported", Message: "no controls",
	})
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}

	if !strings.Contains(string(failed), `"retryable":true`) {
		t.Errorf("failure payload lacks retryable: %s", failed)
	}
	if strings.Contains(string(refused), `"retryable"`) {
		t.Errorf("refusal payload carries retryable: %s", refused)
	}
}
