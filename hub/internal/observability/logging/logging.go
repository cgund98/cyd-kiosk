package logging

import (
	"log/slog"
	"os"
	"strings"
)

// The values LOG_LEVEL and LOG_FORMAT accept.
const (
	LogLevelDebug = "DEBUG"
	LogLevelWarn  = "WARN"
	LogLevelInfo  = "INFO"

	LogFormatPretty = "PRETTY"
)

func getLevel() slog.Level {
	levelStr := os.Getenv("LOG_LEVEL")

	upper := strings.ToUpper(levelStr)
	if upper == LogLevelDebug {
		return slog.LevelDebug
	}
	if upper == LogLevelWarn {
		return slog.LevelWarn
	}
	return slog.LevelInfo
}

var textHandler = slog.NewTextHandler(os.Stdout, &slog.HandlerOptions{
	Level: getLevel(),
})

var jsonHandler = slog.NewJSONHandler(os.Stdout, &slog.HandlerOptions{
	Level: getLevel(),
})

func getHandler() slog.Handler {
	if strings.ToUpper(os.Getenv("LOG_FORMAT")) == LogFormatPretty {
		return textHandler
	}
	return jsonHandler
}

// Logger is the process logger, configured from LOG_LEVEL and LOG_FORMAT at init.
var Logger *slog.Logger = slog.New(getHandler())
