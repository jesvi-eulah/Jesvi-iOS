#!/usr/bin/env bash
# Publish only the z3s installer and restore package from this workflow run.
set -euo pipefail
shopt -s nullglob
[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
tag="v$VERSION"
repo="$GITHUB_REPOSITORY"
dirs=(packages/jesvi-ios-z3s-"$GITHUB_RUN_ID"-*)
(( ${#dirs[@]} > 0 ))
dir=$(printf '%s\n' "${dirs[@]}" | sort -V | tail -1)
artifact=$(gh api "repos/$repo/actions/runs/$GITHUB_RUN_ID/artifacts?name=${dir##*/}" --jq '.artifacts[0].id')
[[ "$artifact" =~ ^[0-9]+$ ]]
url="$GITHUB_SERVER_URL/$repo/actions/runs/$GITHUB_RUN_ID/artifacts/$artifact"
cd "$dir"
installers=(Jesvi-iOS_"${VERSION}"_????????_fresh_z3s.zip)
restores=(Jesvi-iOS-Restore_"${VERSION}"_????????_z3s.zip)
(( ${#installers[@]} == 1 && ${#restores[@]} == 1 ))
rom=${installers[0]}
restore=${restores[0]}
mkdir assets
verify() {
  local zip=$1 action=$2 mode=$3 hash
  hash=$(sha256sum "$zip" | cut -d' ' -f1)
  [[ "$hash" == "$(awk 'NR == 1 {print $1}' "$zip.sha256")" ]]
  jq -e --arg sha "$GITHUB_SHA" --arg hash "$hash" --arg action "$action" --arg mode "$mode" '
      .source_commit == $sha and .source_dirty == false and .device == "z3s" and
      .action == $action and .mode == $mode and .writes_enabled == true and
      .zip_sha256 == $hash' "$zip.build.json" >/dev/null
  printf '%s  %s\n' "$hash" "$zip" >> assets/SHA256SUMS
}
verify "$rom" install fresh
verify "$restore" restore restore
if [[ "${REBUILD_ONLY:-false}" == true ]]; then
  unzip -tq "$rom"
  unzip -tq "$restore"
  {
    printf '## SM-G988B rebuild %s\n\n' "$tag"
    printf '[Download the rebuilt ZIPs](%s) from commit `%s`. The published release and tag are unchanged.\n\n' "$url" "$GITHUB_SHA"
    printf '**Back up first. Both the fresh installer and Restore erase user data.** Restore only prepares the Android partition layout.\n\n'
    printf 'SHA-256\n\n```\n'
    cat assets/SHA256SUMS
    printf '```\n'
  } >> "$GITHUB_STEP_SUMMARY"
  exit 0
fi
[[ "${REBUILD_ONLY:-false}" == false ]]
cp "$restore" assets/
cat > notes.md <<EOF
Jesvi iOS $tag for **Galaxy S20 Ultra SM-G988B (z3s)**.

**Back up your files off the phone. Both the fresh installer and Restore erase user data.**
Restore prepares the Android partition layout. It does not install Android or recover data.

## Changes

- Mali load now includes both kinds of graphics work that the driver runs in sequence. During animations, a GPU wait of at least 4 ms can briefly lift the minimum GPU clock for the following frames.
- When warm, lightly loaded CPU clusters can drop to lower clocks after the initial touch boost. Existing battery and thermal limits still apply.
- While the screen is off, the touch driver checks less often after interrupts have proved reliable. Disconnected Wi-Fi backs off and wakes on link-up. The USB multiplexer sleeps until reconnection.
- The governor rechecks the display before sleeping to avoid a missed wake during unlock. The kernel log counts long GPU waits for comparison.

## Known issues

Hardware testing is pending. The previous build still had high standby drain, heat and late frames. Full system sleep is blocked. Calls and SMS had no service in earlier testing. Do not rely on this ROM for emergency calls. Browser timeouts and Settings crashes remain under investigation. The lock-screen wallpaper gallery remains disabled.

## Download

[Full Actions package]($url) (GitHub sign-in, retained for 90 days). Extract it once to find **$rom** and **$restore**.
EOF
# The raw installer exceeds GitHub's 2 GiB per-asset limit. Preserve it byte for byte.
bundle="Jesvi-iOS-$tag-z3s-extract-first.zip"
zip -q -6 "$bundle" "$rom"
unzip -p "$bundle" "$rom" | cmp - "$rom"
if (( $(stat -c %s "$bundle") < 2147483648 )); then
  mv "$bundle" assets/
  echo "For the permanent download, extract **$bundle** once and use **$rom** in recovery." >> notes.md
else
  split -b 1900M -d -a 3 --numeric-suffixes=1 "$bundle" "assets/$bundle."
  cat assets/"$bundle".* | cmp - "$bundle"
  echo "For the permanent download, keep all parts together and open **$bundle.001** with 7-Zip to extract **$rom**." >> notes.md
fi
(cd assets && sha256sum "$bundle"* >> SHA256SUMS)
cat >> notes.md <<EOF

Flash only the extracted installer ZIP, never the outer archive or its parts. Verify the installer against **SHA256SUMS**.

[Install guide]($GITHUB_SERVER_URL/$repo/blob/$GITHUB_SHA/docs/release/install.md) · [Android restore guide]($GITHUB_SERVER_URL/$repo/blob/$GITHUB_SHA/docs/release/rollback.md)
EOF
gh release create "$tag" -R "$repo" --target "$GITHUB_SHA" --draft \
  --title "Jesvi iOS $tag · Galaxy S20 Ultra" --notes-file notes.md assets/*
gh release edit "$tag" -R "$repo" --draft=false --latest
