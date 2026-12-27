#!/usr/bin/env bash
# tools/antbox.sh: put this game's antbox toolkit at ../antbox-pinned-<pin>, at the pinned
# GitHub commit (ANTBOX_PIN) with this repo's patches/antbox-*.patch applied on top.
#
# antbox is the public repo AntAir267/antbox. A copy that is not a git clone, or that sits
# on a branch, is refused, never touched. Safe to run again: it does nothing when
# the toolkit is already the pin plus the patches.
set -euo pipefail
cd "$(dirname "$0")/.."
MC=$PWD
URL=${ANTBOX_URL:-https://github.com/AntAir267/antbox.git}
PIN=${ANTBOX_PIN:-$(tr -d ' \n' < ANTBOX_PIN)}      # ANTBOX_PIN=SHA: another commit (check.sh look)
DIR=${XBOXRECOMP_DIR:-$MC/../antbox-pinned-${PIN:0:8}}
mapfile -t PATCHES < <(ls patches/antbox-*.patch 2>/dev/null | sort)

fresh=0
if [[ -e "$DIR" ]]; then
    git -C "$DIR" rev-parse --git-dir >/dev/null 2>&1 || { echo "$DIR is not a working git clone; not touching it"; exit 1; }
    git -C "$DIR" symbolic-ref -q HEAD >/dev/null && { echo "$DIR is on a branch; not touching it (it must be detached at the pin)"; exit 1; }
fi
if [[ ! -e "$DIR" ]]; then
    git clone -q --no-checkout "$URL" "$DIR"
    fresh=1
fi
git -C "$DIR" cat-file -e "$PIN^{commit}" 2>/dev/null || git -C "$DIR" fetch -q "$URL" main
git -C "$DIR" cat-file -e "$PIN^{commit}" || { echo "pin $PIN is not on $URL"; exit 1; }

# Already there? HEAD is PIN plus exactly our patches' subjects, in order, and clean.
want=$(for p in "${PATCHES[@]}"; do git mailinfo -k /dev/null /dev/null < "$p" | sed -n 's/^Subject: //p'; done)
have=$(git -C "$DIR" log --reverse --format=%s "$PIN..HEAD" 2>/dev/null || echo "?")
if [[ $fresh == 0 ]] && git -C "$DIR" merge-base --is-ancestor "$PIN" HEAD 2>/dev/null && [[ "$have" == "$want" ]] \
   && [[ -z "$(git -C "$DIR" status --porcelain --untracked-files=no)" ]]; then
    echo "antbox: $(git -C "$DIR" rev-parse --short HEAD) = $(git -C "$DIR" rev-parse --short "$PIN") + ${#PATCHES[@]} patch(es)"
    exit 0
fi
if [[ $fresh == 0 ]]; then
    [[ -z "$(git -C "$DIR" status --porcelain --untracked-files=no)" ]] \
        || { echo "$DIR has uncommitted changes; not touching it"; exit 1; }
fi
git -C "$DIR" checkout -q --detach -f "$PIN"
for p in "${PATCHES[@]}"; do
    git -C "$DIR" am -q --committer-date-is-author-date "$MC/$p"
done
echo "antbox: $(git -C "$DIR" rev-parse --short HEAD) = $(git -C "$DIR" rev-parse --short "$PIN") + ${#PATCHES[@]} patch(es)"
