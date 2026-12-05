package event

import "strings"

// Kind is what an event is for.
type Kind int

// The kinds an event type can have.
const (
	KindUnknown Kind = iota
	KindState
	KindIntent
	KindRefused
	KindFailed
	KindConfig
)

// Namespace is TypePrefix and the version together: the leading segments every
// type shares. A payload appends its own kind and name to this.
const Namespace = TypePrefix + "." + TypeVersion

// IntentType is the type of an intent from the kiosk.
func IntentType(utility string) string { return Namespace + ".intent." + utility }

// RefusedType is the type of an intent the hub would not accept.
func RefusedType() string { return Namespace + ".error.refused" }

// FailedType is the type of an intent or refresh the hub accepted and could not
// carry out.
func FailedType() string { return Namespace + ".error.failed" }

// ConfigType is the type of the enabled-utilities event.
func ConfigType() string { return Namespace + ".config" }

// ParseType splits a type into its kind and, for state and intent types, the
// utility name. Anything outside the fixed prefix is rejected, so a message from
// another producer on the same broker is dropped rather than parsed.
func ParseType(t string) (Kind, string, bool) {
	rest, ok := strings.CutPrefix(t, Namespace+".")
	if !ok {
		return KindUnknown, "", false
	}

	switch rest {
	case "config":
		return KindConfig, "", true
	case "error.refused":
		return KindRefused, "", true
	case "error.failed":
		return KindFailed, "", true
	}

	if name, ok := strings.CutPrefix(rest, "state."); ok && ValidUtility(name) {
		return KindState, name, true
	}
	if name, ok := strings.CutPrefix(rest, "intent."); ok && ValidUtility(name) {
		return KindIntent, name, true
	}

	return KindUnknown, "", false
}
