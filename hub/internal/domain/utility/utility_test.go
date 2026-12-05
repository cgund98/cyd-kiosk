package utility_test

import (
	"errors"
	"fmt"
	"testing"

	"github.com/cgund98/cyd-kiosk/hub/internal/domain/utility"
)

func TestClassifyKeepsAFailure(t *testing.T) {
	err := utility.Fail("rate_limited", "429", true)

	got := utility.Classify(err)
	if got.Code != "rate_limited" || !got.Retryable || got.Refused {
		t.Errorf("Classify = %+v", got)
	}
}

func TestClassifyRefusal(t *testing.T) {
	got := utility.Classify(utility.Refuse("unsupported", "no controls"))
	if !got.Refused {
		t.Errorf("refusal not marked: %+v", got)
	}
	if got.Retryable {
		t.Errorf("refusal is retryable: %+v", got)
	}
}

func TestClassifyPlainErrorIsNotRetryable(t *testing.T) {
	got := utility.Classify(errors.New("boom"))
	if got.Code != "internal" || got.Retryable || got.Refused {
		t.Errorf("Classify = %+v", got)
	}
}

func TestClassifyFindsWrappedFailures(t *testing.T) {
	err := fmt.Errorf("refresh: %w", utility.Fail("network", "dial", true))

	got := utility.Classify(err)
	if got.Code != "network" || !got.Retryable {
		t.Errorf("Classify = %+v", got)
	}
}
