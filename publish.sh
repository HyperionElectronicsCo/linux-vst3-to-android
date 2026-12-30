#!/data/data/com.termux/files/usr/bin/bash
# Run from the unzipped folder in Termux: copies these files onto a fresh clone,
# builds the .deb and APT repo, pushes, and enables GitHub Pages.
set -e
SRC="$(cd "$(dirname "$0")" && pwd)"
SLUG="HyperionElectronicsCo/linux-vst3-to-android"
BRANCH="main"
PAGES="https://hyperionelectronicsco.github.io/linux-vst3-to-android"
CLONE="$HOME/linux-vst3-to-android-publish"

for pair in git:git gh:gh dpkg-deb:dpkg apt-ftparchive:apt-ftparchive gzip:gzip; do
    command -v "${pair%:*}" >/dev/null || pkg install -y "${pair#*:}"
done
[ -z "$GPG_KEY" ] || command -v gpg >/dev/null || pkg install -y gnupg

gh auth status >/dev/null 2>&1 || gh auth login
gh auth setup-git

rm -rf "$CLONE"
gh repo clone "$SLUG" "$CLONE"
cd "$CLONE"
BRANCH="$(git branch --show-current)"
git config user.name >/dev/null || git config user.name "Hyperion Electronics"
git config user.email >/dev/null || git config user.email "noreply@github.com"

for f in README.md VERSION glibc_shim.c pack_single.py linux-vst3-to-android install.sh build_deb_repo.sh publish.sh; do
    cp "$SRC/$f" .
done

bash build_deb_repo.sh

git add -A
git update-index --chmod=+x linux-vst3-to-android install.sh build_deb_repo.sh publish.sh
git diff --cached --stat
read -r -p "Push these changes to $SLUG ($BRANCH)? [y/N] " answer
[ "$answer" = y ] || { echo "Nothing pushed. Files are in $CLONE"; exit 0; }
git diff --cached --quiet || git commit -m "Release $(cat VERSION)"
git push origin "$BRANCH"

if ! gh api "repos/$SLUG/pages" >/dev/null 2>&1; then
    gh api -X POST "repos/$SLUG/pages" -f "source[branch]=$BRANCH" -f "source[path]=/docs" >/dev/null ||
        echo "Enable Pages by hand: repo Settings > Pages > $BRANCH /docs"
fi

echo
echo "Pushed. GitHub Pages can take a few minutes to update. Then users install with:"
echo "  mkdir -p \$PREFIX/etc/apt/sources.list.d"
echo "  echo \"deb [trusted=yes] $PAGES ./\" > \$PREFIX/etc/apt/sources.list.d/hyperion.list"
echo "  pkg update && pkg install linux-vst3-to-android"
