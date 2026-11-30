#!/bin/sh
set -eu

if [ "$#" -ne 4 ]; then
    echo "Usage: $0 PACKAGE.deb OUTPUT_DIR CODENAME GPG_KEY_ID" >&2
    exit 2
fi

package=$1
output=$2
codename=$3
key_id=$4

case "$codename" in
    *[!A-Za-z0-9._-]*|'') echo "Invalid APT codename: $codename" >&2; exit 2 ;;
esac
for command_name in dpkg-scanpackages apt-ftparchive gzip gpg; do
    command -v "$command_name" >/dev/null 2>&1 || {
        echo "$command_name is required to build the APT repository." >&2
        exit 1
    }
done
test -f "$package"

pool="$output/pool/main/f/flecha"
binary="$output/dists/$codename/main/binary-amd64"
mkdir -p "$pool" "$binary"
cp "$package" "$pool/"

(
    cd "$output"
    dpkg-scanpackages --arch amd64 pool > "dists/$codename/main/binary-amd64/Packages"
)
gzip -n -9 -c "$binary/Packages" > "$binary/Packages.gz"

release="$output/dists/$codename/Release"
apt-ftparchive \
    -o "APT::FTPArchive::Release::Origin=Flecha" \
    -o "APT::FTPArchive::Release::Label=Flecha" \
    -o "APT::FTPArchive::Release::Suite=$codename" \
    -o "APT::FTPArchive::Release::Codename=$codename" \
    -o "APT::FTPArchive::Release::Architectures=amd64" \
    -o "APT::FTPArchive::Release::Components=main" \
    release "$output/dists/$codename" > "$release"

gpg --batch --yes --local-user "$key_id" --clearsign \
    --output "$output/dists/$codename/InRelease" "$release"
gpg --batch --yes --local-user "$key_id" --armor --detach-sign \
    --output "$output/dists/$codename/Release.gpg" "$release"
