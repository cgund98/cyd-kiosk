package config

import (
	"errors"
	"fmt"

	"github.com/joho/godotenv"
	"github.com/kelseyhightower/envconfig"
)

// Config holds the settings that must be read before the YAML file is opened.
// Everything else lives in that file: the broker, the kiosks, and the utilities.
// LOG_LEVEL and LOG_FORMAT are read by the logging package at init.
type Config struct {
	// ConfigFile is the path to the YAML file that names the broker, the
	// kiosks, and the utilities to run.
	ConfigFile string `envconfig:"CONFIG_FILE" default:"config.yaml"`
}

// LoadConfig reads the environment, loading a .env file first when one exists.
func LoadConfig() (*Config, error) {
	_ = godotenv.Load()

	var cfg Config
	if err := envconfig.Process("", &cfg); err != nil {
		return nil, fmt.Errorf("error processing config: %w", err)
	}

	if cfg.ConfigFile == "" {
		return nil, errors.New("CONFIG_FILE is empty")
	}

	return &cfg, nil
}
