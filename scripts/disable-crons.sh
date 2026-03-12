#!/bin/bash
# disable-crons.sh — Remove research-related cron jobs
# Run this when the audit is complete.

crontab -l 2>/dev/null | grep -v 'backup-to-external' | grep -v 'check-research-agent' | crontab -
echo "Research cron jobs disabled."
crontab -l
