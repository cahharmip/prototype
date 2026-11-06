#!/bin/sh
# ONE TIME, from the game repo root:  sh .githooks/setup-engine-repo.sh [path]   (default: ../dx11-engine next to this repo)
# Creates the dx11-engine repo if it does not exist, turns the hooks on, and sends the current Engine/ into it.
set -e
top=$(git rev-parse --show-toplevel)
cd "$top"
target=${1:-"$top/../dx11-engine"}

if [ ! -d "$target/.git" ]; then
	git init -q -b main "$target"
	echo "created $target"
fi
# a normal (non-bare) repo refuses pushes into its checked-out branch; this makes a push also update its files
git -C "$target" config receive.denyCurrentBranch updateInstead
target=$(cd "$target" && pwd)

git config core.hooksPath .githooks
git config engine.repo "$target"

git subtree push --prefix=Engine "$target" main
echo "dx11-engine at $target: $(git -C "$target" rev-list --count main) commits"
