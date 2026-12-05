package utility_test

import (
	"encoding/json"
	"strings"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

// The two error kinds are separate structs, so they cannot be confused on the wire.
func TestErrorPayloadTypes(t *testing.T) {
	if got := (utility.FailedPayload{}).DetailType(); got != "com.github.cgund98.cyd-desk.v1.error.failed" {
		t.Errorf("failed type = %q", got)
	}
	if got := (utility.RefusedPayload{}).DetailType(); got != "com.github.cgund98.cyd-desk.v1.error.refused" {
		t.Errorf("refused type = %q", got)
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
