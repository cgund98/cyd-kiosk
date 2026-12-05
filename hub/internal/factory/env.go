package factory

import "os"

// lookupEnv is a variable so tests can supply an environment without touching
// the process environment.
var lookupEnv = os.LookupEnv
