package event

import (
	"regexp"
	"strings"
)

const (
	// IntentSubscription is the filter the hub subscribes to. One topic per
	// kiosk, because the envelope already names the utility.
	IntentSubscription = "kiosk/+/intent"

	segmentKiosk  = "kiosk"
	segmentState  = "state"
	segmentEvent  = "event"
	segmentIntent = "intent"
	segmentConfig = "config"
	topicSegments = 3
)

var (
	kioskIDPattern = regexp.MustCompile(`^[A-Za-z0-9_-]+$`)
	utilityPattern = regexp.MustCompile(`^[a-z][a-z0-9_]*$`)
)

// ValidKioskID reports whether id is safe to use as a topic segment.
func ValidKioskID(id string) bool { return kioskIDPattern.MatchString(id) }

// ValidUtility reports whether name is safe to use as a topic segment and as a
// state store key.
func ValidUtility(name string) bool { return utilityPattern.MatchString(name) }

// StateTopic is the retained topic for one utility on one kiosk.
func StateTopic(kioskID, utility string) string {
	return strings.Join([]string{segmentKiosk, kioskID, segmentState, utility}, "/")
}

// EventTopic carries one-off events: errors and toasts. Not retained.
func EventTopic(kioskID string) string {
	return strings.Join([]string{segmentKiosk, kioskID, segmentEvent}, "/")
}

// IntentTopic carries intents from the kiosk to the hub.
func IntentTopic(kioskID string) string {
	return strings.Join([]string{segmentKiosk, kioskID, segmentIntent}, "/")
}

// ConfigTopic carries the enabled-utilities event. Retained.
func ConfigTopic(kioskID string) string {
	return strings.Join([]string{segmentKiosk, kioskID, segmentConfig}, "/")
}

// ParseIntentTopic returns the kiosk id from kiosk/<id>/intent.
func ParseIntentTopic(topic string) (string, bool) {
	parts := strings.Split(topic, "/")
	if len(parts) != topicSegments {
		return "", false
	}
	if parts[0] != segmentKiosk || parts[2] != segmentIntent {
		return "", false
	}
	if !ValidKioskID(parts[1]) {
		return "", false
	}
	return parts[1], true
}
