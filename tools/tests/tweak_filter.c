#include <stdbool.h>
#include <stdio.h>

#include "../../userland/src/tweak_filter.h"

static int failures;

static void
check(const char *name, bool got, bool want)
{
	if (got != want) {
		fprintf(stderr, "%s: got %d, want %d\n", name, got, want);
		failures++;
	}
}

int
main(void)
{
	check("Settings skips the Cask3 hook", rw_settings_animation("Preferences", NULL, "Cask3.plist"), true);
	check("Settings bundle only", rw_settings_animation(NULL, "com.apple.Preferences", "Cask3.plist"), true);
	check("other apps keep Cask3", rw_settings_animation("SpringBoard", NULL, "Cask3.plist"), false);
	check("keep PreferenceLoader", rw_settings_animation("Preferences", NULL, "PreferenceLoader.plist"), false);
	check("keep Tweaks", rw_settings_animation("Preferences", NULL, "RedwoodCellular.plist"), false);
	check("no filter matches everywhere",
	    rw_tweak_filter_matches(false, false, false, false, false, false, false), true);
	check("single matching bundle",
	    rw_tweak_filter_matches(true, true, false, false, false, false, false), true);
	check("single nonmatching executable",
	    rw_tweak_filter_matches(false, false, true, false, false, false, false), false);
	check("default mode requires every specified filter",
	    rw_tweak_filter_matches(true, true, true, false, false, false, false), false);
	check("default mode accepts every specified filter",
	    rw_tweak_filter_matches(true, true, true, true, false, false, false), true);
	check("Any mode accepts one matching filter",
	    rw_tweak_filter_matches(true, true, true, false, false, false, true), true);
	check("Any mode rejects when none match",
	    rw_tweak_filter_matches(true, false, true, false, true, false, true), false);
	check("absent filters are ignored in All mode",
	    rw_tweak_filter_matches(false, false, true, true, false, false, false), true);
	return failures != 0;
}
