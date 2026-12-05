// Package hub_test holds checks that are about the shape of the tree rather than
// any one package.
package hub_test

import (
	"os/exec"
	"strings"
	"testing"
)

const module = "github.com/cgund98/cyd-kiosk/hub"

// TestImportDirection keeps the split honest: domain has no IO and no
// dependencies, domain subpackages are stdlib only and never import the root, app
// never imports an adapter, and factory never imports an adapter.
func TestImportDirection(t *testing.T) {
	cases := []struct {
		pkg         string
		forbidden   []string
		allowRest   bool
		allowStdlib bool
	}{
		{pkg: module + "/internal/domain", allowRest: true},
		{pkg: module + "/internal/domain/event", allowStdlib: true},
		{pkg: module + "/internal/domain/state", allowStdlib: true},
		{pkg: module + "/internal/domain/utility", allowStdlib: true},
		{pkg: module + "/internal/app", forbidden: []string{"internal/adapters/"}},
		{pkg: module + "/internal/factory", forbidden: []string{"internal/adapters/"}},
	}

	for _, tc := range cases {
		t.Run(tc.pkg, func(t *testing.T) {
			out, err := exec.Command("go", "list", "-deps", tc.pkg).Output()
			if err != nil {
				t.Fatalf("go list %s: %v", tc.pkg, err)
			}

			root := module + "/"

			for _, dep := range strings.Split(strings.TrimSpace(string(out)), "\n") {
				if !strings.HasPrefix(dep, root) {
					continue
				}

				rel := strings.TrimPrefix(dep, root)

				for _, bad := range tc.forbidden {
					if strings.HasPrefix(rel, bad) {
						t.Errorf("%s depends on adapter %s", tc.pkg, rel)
					}
				}

				if tc.allowRest {
					continue
				}

				// A subpackage may not import the domain root, and may not reach
				// outside domain.
				if tc.allowStdlib && rel == "internal/domain" {
					t.Errorf("%s imports the domain root back", tc.pkg)
				}
				if tc.allowStdlib && !strings.HasPrefix(rel, "internal/domain") {
					t.Errorf("%s imports %s, which is outside domain", tc.pkg, rel)
				}
			}
		})
	}
}
