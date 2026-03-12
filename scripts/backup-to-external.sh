#!/bin/bash
# backup-to-external.sh — rsync ~/code to external drive
# Runs via cron. Skips silently if drive is not mounted.

EXTERNAL="/Volumes/r_d"
SOURCE="$HOME/code/"
DEST="$EXTERNAL/backups/code/"
LOG="$EXTERNAL/backups/backup.log"

# Skip if drive not mounted
if [[ ! -d "$EXTERNAL" ]]; then
    exit 0
fi

echo "[$(date)] Starting backup..." >> "$LOG"

rsync -av --delete \
    --exclude '.git/objects' \
    --exclude 'node_modules' \
    --exclude '__pycache__' \
    --exclude '.DS_Store' \
    --exclude 'logs/' \
    "$SOURCE" "$DEST" >> "$LOG" 2>&1

echo "[$(date)] Backup complete." >> "$LOG"
