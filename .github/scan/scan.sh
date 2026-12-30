#!/usr/bin/env bash
# Thr0wback PR scanner. It reads the PR's files as data and never runs them.
# Says no to: Apple firmware, anything that can't be read (programs, archives,
# unknown binary files), malware (ClamAV plus clear patterns), activation
# bypass and piracy, and any change to .github (the scanner and the agent).
# Usage: scan.sh BASE HEAD REPORT.md      (CLAM_DB=dir uses that virus list)
set -u
BASE=$1 HEAD=$2 OUT=$3
WORK=$(mktemp -d); FILES="$WORK/files"; mkdir -p "$FILES"
trap 'rm -rf "$WORK"' EXIT
NO=() ; N=0
no() { NO+=("- \`$1\`: $2"); }
show() { printf '%s' "$1" | LC_ALL=C tr -d '\000-\037\177`<>' | cut -c1-120; }
hex() { dd if="$1" bs=1 skip="$2" count="$3" 2>/dev/null | od -An -tx1 | tr -d ' \n'; }
MB=$(git merge-base "$BASE" "$HEAD" 2>/dev/null || echo "$BASE")

# Clear patterns. Each one is something a real tool for old iPhones never needs.
BIDI=$'\xe2\x80[\xaa-\xae]|\xe2\x81[\xa6-\xa9]'
RULES=(
 'a reverse shell (gives a stranger control of the phone)|/dev/(tcp|udp)/|\bnc(at)?\b[^#]*\s-[a-z]*e\s|socat\b.*exec:|dup2\([^)]*fileno\(\)|bash -i\b.*[>&]'
 'a download-and-run trick (gets a program and runs it right away)|(curl|wget)\b[^|#]*\|\s*(sudo\s+)?(ba|z|da|k)?sh\b|(curl|wget)\b[^|#]*\|\s*(sudo\s+)?(python|perl|ruby|node)\b|DownloadString\(|\bIEX\s*\(|powershell\b.*-enc'
 'a crypto miner|stratum\+(tcp|ssl)://|\bxmrig\b|cryptonight|coinhive|minergate|nicehash'
 'hidden code (runs scrambled text as code)|(eval|exec)\s*\(\s*(base64|atob|unescape|String\.fromCharCode|codecs\.decode|zlib\.decompress|bytes\.fromhex|marshal\.loads)|base64\s+(-d|--decode)\b[^#]*\|\s*(ba)?sh\b'
 'a data leak to a stranger (webhook, paste site, tunnel)|discord(app)?\.com/api/webhooks|api\.telegram\.org/bot|hooks\.slack\.com/services|pastebin\.com/raw|\bngrok(-free)?\.(io|app)\b|\btransfer\.sh\b|webhook\.site|interact\.sh|requestbin|burpcollaborator'
 'a password or key grab|/etc/shadow|master\.passwd|keychain-2\.db|keychain_dumper|Login Data|cookies\.sqlite|\.ssh/id_(rsa|ed25519|ecdsa)|\.aws/credentials|ACTIONS_RUNTIME_TOKEN|ANTHROPIC_API_KEY'
 'a disk wipe or freeze trick|\brm\s+-[a-zA-Z]*[rf][a-zA-Z]*\s+(/|/\*|~/?|\$HOME/?)(["'"'"']|\s|$)|:\(\)\s*\{\s*:\s*\|\s*:\s*&\s*\}|\bof=/dev/r?disk0(s1|s2)?(\s|$)|\bof=/dev/sd[a-z](\s|$)'
)
BYPASS='iTunesHasConnected|activation.?bypass|hacktivat|lockdownd.?patch|free.?paid.?app|iap.?crack|localiap|iapfree'

while IFS= read -r -d '' st && IFS= read -r -d '' p; do
  N=$((N+1)); d=$(show "$p")
  case "$p" in
    .github|.github/*|CODEOWNERS|docs/CODEOWNERS)
      no "$d" "changes .github (the scanner, the AI agent, CODEOWNERS). A PR can't change those. Only Omar can, himself."; continue ;;
  esac
  if printf '%s' "$p" | LC_ALL=C grep -qP "$BIDI"; then no "$d" "its name has hidden text-direction letters (a known trick)."; continue; fi
  [ "$st" = D ] && continue
  l=$(git ls-tree -z "$HEAD" -- "$p" | tr -d '\0'); mode=${l%% *}
  case "$mode" in
    120000) no "$d" "a link to another place. Links aren't allowed (they can point at secrets)."; continue ;;
    160000) no "$d" "a link to another repo (submodule). Not allowed: that code isn't in this PR."; continue ;;
  esac
  f="$FILES/$p"; mkdir -p "$(dirname "$f")"
  git cat-file blob "$HEAD:$p" > "$f" 2>/dev/null || { no "$d" "couldn't be read."; continue; }
  name=${p##*/}; lname=$(printf '%s' "$name" | tr 'A-Z' 'a-z'); ext=${lname##*.}; [ "$ext" = "$lname" ] && ext=

  # 1. Apple firmware, by name
  case "$ext" in ipsw|im4p|im4m|im4r|img3|img4|dmg|bbfw|ipa|mse|ipd)
    no "$d" "an Apple firmware or app file (.$ext). Not allowed."; continue ;; esac
  case "$lname" in kernelcache*|firmware.mse|osos|osos.bin|buildmanifest.plist|restore.plist|iboot*|ibss*|ibec*|llb.*|devicetree.*|sep-firmware*|applelogo*.img3|batterycharging*.img3)
    no "$d" "has the name of an Apple firmware part. Not allowed."; continue ;; esac

  # 2. Apple firmware, by what's inside (a renamed file is still caught)
  [ -s "$f" ] || continue
  m0=$(hex "$f" 0 8); m100=$(hex "$f" 256 4)
  case "$m0" in 33676d49*|38393030*|636f6d706c7a7373*|636f6d706c7a766e*) no "$d" "is Apple firmware inside (IMG3 / 8900 / kernelcache). Not allowed."; continue ;; esac
  [ "$m100" = 5d69685b ] && { no "$d" "is iPod firmware inside. Not allowed."; continue; }
  if [ "${m0:0:2}" = 30 ] && head -c 24 "$f" | LC_ALL=C grep -aqE 'IMG4|IM4P|IM4M|IM4R'; then no "$d" "is Apple firmware inside (IMG4). Not allowed."; continue; fi
  for o in 0 2048 4096; do
    if dd if="$f" bs=1 skip=$o count=7 2>/dev/null | LC_ALL=C grep -aqE '^(87[0-9]{2}|8900)[12]\.0'; then no "$d" "is iPod nano / Apple chip firmware inside. Not allowed."; continue 2; fi
  done
  [ "$(tail -c 512 "$f" | head -c 4 | od -An -tx1 | tr -d ' \n')" = 6b6f6c79 ] && { no "$d" "is an Apple disk image inside. Not allowed."; continue; }

  # 3. Things nobody can read: programs, archives, unknown binary files
  desc=$(file -b -- "$f"); mime=$(file -b --mime-type -- "$f")
  case "$desc" in
    *Mach-O*|*ELF*|*PE32*|*"MS-DOS executable"*|*COFF*|*"Java class"*|*"compiled Java"*|*Dalvik*|*"shared library"*)
      no "$d" "a finished program ($(show "${desc%%,*}")). Nobody can read it, so it could hide anything. Send the source code; Omar builds it."; continue ;;
    *"Zip archive"*|*"Debian binary package"*|*gzip*|*"XZ compressed"*|*bzip2*|*7-zip*|*"RAR archive"*|*"tar archive"*|*Zstandard*|*LZMA*|*cpio*|*"xar archive"*|*"ISO 9660"*|*"Disk Image"*|*squashfs*|*filesystem*|*"boot sector"*|*"current ar archive"*)
      no "$d" "an archive or disk ($(show "${desc%%,*}")). Send the files themselves, not packed."; continue ;;
  esac
  if ! LC_ALL=C grep -qI '' "$f"; then
    case "$mime" in image/*|audio/*|font/*|video/mp4|application/pdf|application/x-bplist|application/font-sfnt) ;;
      *) no "$d" "a binary file nobody can read ($(show "${desc%%,*}")). It could be locked firmware or a hidden program. Not allowed."; continue ;; esac
    continue
  fi

  # 4. Text: malware patterns
  hit=0
  for r in "${RULES[@]}"; do
    why=${r%%|*}; re=${r#*|}
    if LC_ALL=C grep -qiE -- "$re" "$f"; then no "$d" "looks like $why."; hit=1; fi
  done
  case "$lname" in *.md|*.txt|license*|copying*) doc=1 ;; *) doc=0 ;; esac
  if [ $doc = 0 ] && LC_ALL=C grep -qP "$BIDI" "$f"; then no "$d" "has hidden text-direction letters in code (Trojan Source trick)."; hit=1; fi
  # 5. Activation bypass and piracy (docs may name the rules)
  if [ $doc = 0 ] && LC_ALL=C grep -qiE -- "$BYPASS" "$f"; then no "$d" "is activation bypass or piracy code. Not allowed."; fi
done < <(git diff --no-renames --name-status -z "$MB" "$HEAD")

# 6. Antivirus (ClamAV) over every file in the PR. If it can't run, the answer is no.
AV=""
if [ -n "$(ls -A "$FILES")" ]; then
  if command -v clamscan >/dev/null && { [ -n "${CLAM_DB:-}" ] || ls /var/lib/clamav/*.c[lv]d >/dev/null 2>&1; }; then
    AV=$(clamscan -r --infected --no-summary --scan-archive=yes ${CLAM_DB:+-d "$CLAM_DB"} -- "$FILES" 2>&1); rc=$?
  elif command -v docker >/dev/null && docker info >/dev/null 2>&1; then
    AV=$(docker run --rm -v "$FILES:/scandir:ro" clamav/clamav:stable clamscan -r --infected --no-summary /scandir 2>&1 | sed "s#/scandir/#$FILES/#"); rc=${PIPESTATUS[0]}
  else rc=9; fi
  case $rc in
    0) ;;
    1) while IFS= read -r line; do case "$line" in *" FOUND") x=${line#"$FILES/"}; y=${x#*: }; no "$(show "${x%%: *}")" "the antivirus found malware ($(show "${y% FOUND}"))." ;; esac; done <<< "$AV" ;;
    *) NO+=("- The antivirus couldn't run, so the PR can't be checked. Re-run the scanner later.") ;;
  esac
fi

{
  echo '<!-- thr0wback-scanner -->'
  if [ ${#NO[@]} -gt 0 ]; then
    echo "### 🚫 Scanner: no"
    echo "It read $N changed files and found ${#NO[@]} problem(s). This PR can't be merged like this."
    echo; printf '%s\n' "${NO[@]}"; echo
    echo "See CONTRIBUTING.md for what Thr0wback takes."
  else
    echo "### ✅ Scanner: clean"
    echo "It read $N changed files. No Apple firmware, no malware (antivirus too), no bypass or piracy, nothing it can't read."
  fi
} > "$OUT"
cat "$OUT"
[ ${#NO[@]} -eq 0 ]
