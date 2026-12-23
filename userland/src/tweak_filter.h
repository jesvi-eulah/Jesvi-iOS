/* SPDX-License-Identifier: MIT */
#ifndef REDWOOD_TWEAK_FILTER_H
#define REDWOOD_TWEAK_FILTER_H

#include <stdbool.h>
#include <string.h>

/* Isolate the table animation hook from Settings only. Cask3's preference
 * pane is discovered separately by PreferenceLoader and remains available. */
static inline bool
rw_settings_animation(const char *executable, const char *bundle, const char *file)
{
	return ((executable && !strcmp(executable, "Preferences")) ||
	    (bundle && !strcmp(bundle, "com.apple.Preferences"))) &&
	    !strcmp(file, "Cask3.plist");
}

/* Match Substrate filter semantics: omitted Mode means All; Mode = Any means OR. */
static inline bool
rw_tweak_filter_matches(bool has_bundles, bool bundle_hit,
    bool has_executables, bool executable_hit,
    bool has_classes, bool class_hit, bool any)
{
	if (!has_bundles && !has_executables && !has_classes) {
		return true;
	}
	if (any) {
		return (has_bundles && bundle_hit) ||
		    (has_executables && executable_hit) ||
		    (has_classes && class_hit);
	}
	return (!has_bundles || bundle_hit) &&
	    (!has_executables || executable_hit) &&
	    (!has_classes || class_hit);
}

#endif
