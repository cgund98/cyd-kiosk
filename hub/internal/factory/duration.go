package factory

import (
	"fmt"
	"time"

	"go.yaml.in/yaml/v3"
)

// Duration is a time.Duration written as a Go duration string, such as 30s or
// 10m. It is a wrapper because time.Duration has no YAML scalar form.
type Duration struct {
	time.Duration
}

// UnmarshalYAML parses the scalar with time.ParseDuration.
func (d *Duration) UnmarshalYAML(node *yaml.Node) error {
	if node.Kind != yaml.ScalarNode {
		return fmt.Errorf("expected a duration string, got %s", node.ShortTag())
	}

	parsed, err := time.ParseDuration(node.Value)
	if err != nil {
		return fmt.Errorf("invalid duration %q", node.Value)
	}

	d.Duration = parsed
	return nil
}
