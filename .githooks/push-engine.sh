#!/bin/sh
# Mirror Engine/ into the dx11-engine repo when the commits just made touched it (git subtree push).
# $1 = the commit before them (post-commit passes HEAD~1, post-merge passes ORIG_HEAD).
# Off until `git config engine.repo <path or url>` is set (setup-engine-repo.sh does that).

target=$(git config --get engine.repo)
[ -n "$target" ] || exit 0
# only what lands on main is the engine; work on other branches arrives when it is merged
[ "$(git symbolic-ref --short -q HEAD)" = "main" ] || exit 0

before=$1
if git rev-parse -q --verify "$before^{commit}" >/dev/null; then
	git diff --quiet "$before" HEAD -- Engine && exit 0 # Engine/ untouched: nothing to send
fi

echo "[dx11-engine] Engine/ changed -> git subtree push --prefix=Engine $target main"
if git subtree push --prefix=Engine "$target" main >/dev/null 2>&1; then
	echo "[dx11-engine] done"
else
	# never block the commit: it is already made, only the mirror failed
	echo "[dx11-engine] push FAILED. Run it by hand to see why: git subtree push --prefix=Engine \"$target\" main"
fi
exit 0
