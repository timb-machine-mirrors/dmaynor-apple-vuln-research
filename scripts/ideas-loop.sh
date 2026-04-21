#!/bin/bash
# ideas-loop.sh — Research loop driven by a user-editable idea queue.
#
# Reads the first PENDING/ACTIVE idea from research-ideas.md, runs a
# Claude session on it via the prompt in scripts/ideas-loop-prompt.md,
# then loops. Exits when the prompt writes "## ALL IDEAS COMPLETE" into
# research-ideas.md or when the kill flag file exists.
#
# Usage:
#   tmux new-session -d -s ideas './scripts/ideas-loop.sh'
#   tmux new-session -d -s ideas './scripts/ideas-loop.sh --max 20 --cooldown 120'
#   ./scripts/ideas-loop.sh --dry-run    # show what it would do, don't call claude
#   touch /tmp/ideas-loop.stop           # graceful stop after current iteration
#
# Each iteration:
#   1. git pull --rebase (coordinate with other loops / machines)
#   2. check for an actionable idea (PENDING or ACTIVE)
#   3. run claude with the prompt + current research-ideas.md content
#   4. git pull --rebase && git push (capture whatever the session committed)
#   5. sleep COOLDOWN
#   6. if research-ideas.md contains "## ALL IDEAS COMPLETE", exit

set -euo pipefail

# --- args -------------------------------------------------------------
MAX_ITERATIONS=0
COOLDOWN=60
DRY_RUN=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --max)       MAX_ITERATIONS="$2"; shift 2 ;;
        --cooldown)  COOLDOWN="$2"; shift 2 ;;
        --dry-run)   DRY_RUN=1; shift ;;
        -h|--help)
            sed -n '2,25p' "$0"
            exit 0 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

# --- config -----------------------------------------------------------
REPO_DIR="$(cd "$(dirname "$0")/.." && pwd)"
IDEAS_FILE="$REPO_DIR/research-ideas.md"
PROMPT_FILE="$REPO_DIR/scripts/ideas-loop-prompt.md"
LOG_DIR="$REPO_DIR/logs"
LOG_FILE="$LOG_DIR/ideas-loop.log"
KILL_FLAG="/tmp/ideas-loop.stop"
HEARTBEAT="$REPO_DIR/.ideas-loop-heartbeat"

mkdir -p "$LOG_DIR"

# --- preconditions ----------------------------------------------------
[[ -f "$IDEAS_FILE"  ]] || { echo "missing $IDEAS_FILE"  >&2; exit 2; }
[[ -f "$PROMPT_FILE" ]] || { echo "missing $PROMPT_FILE" >&2; exit 2; }

# --- helpers ----------------------------------------------------------
log() {
    local msg="[$(date '+%F %T')] $*"
    echo "$msg" | tee -a "$LOG_FILE"
}

all_done() {
    grep -q '^## ALL IDEAS COMPLETE' "$IDEAS_FILE" 2>/dev/null
}

actionable_count() {
    # Count ideas with Status: PENDING or Status: ACTIVE (case-insensitive).
    grep -c -iE '^-[ \t]*\*\*Status:\*\*[ \t]*(PENDING|ACTIVE)' "$IDEAS_FILE" 2>/dev/null \
        || true
}

next_idea_id() {
    # Extract the first PENDING/ACTIVE idea's heading (## IDEA-NNN: ...).
    awk '
      /^## IDEA-[0-9]+:/ { current = $0 }
      /^-[ \t]*\*\*Status:\*\*[ \t]*(PENDING|ACTIVE)/ && current != "" { print current; exit }
    ' "$IDEAS_FILE"
}

# --- trap -------------------------------------------------------------
trap 'log "received signal, exiting"; exit 0' INT TERM

# --- caffeinate so laptop stays awake ---------------------------------
if command -v caffeinate >/dev/null 2>&1; then
    caffeinate -dims -w $$ &
    CAFFEINATE_PID=$!
    trap "kill $CAFFEINATE_PID 2>/dev/null; log 'loop exiting'; exit" EXIT INT TERM
fi

# --- banner -----------------------------------------------------------
log "────────────────────────────────────────────────────────────"
log "ideas-loop starting | repo=$REPO_DIR"
log "max=${MAX_ITERATIONS} cooldown=${COOLDOWN}s dry_run=${DRY_RUN}"
log "ideas=$IDEAS_FILE"
log "prompt=$PROMPT_FILE"
log "kill_flag=$KILL_FLAG (touch to stop after current iteration)"

iteration=0
while true; do
    iteration=$((iteration + 1))
    date +%s > "$HEARTBEAT"

    # --- exit conditions ---
    if [[ -f "$KILL_FLAG" ]]; then
        log "kill flag $KILL_FLAG present — stopping"
        rm -f "$KILL_FLAG"
        break
    fi
    if [[ "$MAX_ITERATIONS" -gt 0 ]] && [[ "$iteration" -gt "$MAX_ITERATIONS" ]]; then
        log "max iterations reached ($MAX_ITERATIONS) — stopping"
        break
    fi
    if all_done; then
        log "research-ideas.md has 'ALL IDEAS COMPLETE' marker — stopping"
        break
    fi

    # --- sync git ---
    cd "$REPO_DIR"
    if git pull --rebase --quiet 2>> "$LOG_FILE"; then
        :
    else
        log "git pull --rebase failed; continuing anyway"
    fi

    # --- actionable check ---
    count=$(actionable_count)
    if [[ "$count" -eq 0 ]]; then
        log "no PENDING/ACTIVE ideas remaining — marking ALL IDEAS COMPLETE and exiting"
        # Only add the marker if it's not already there (should never be reached
        # since all_done above would have caught it, but defensive).
        if ! all_done; then
            awk 'NR==1 { print "## ALL IDEAS COMPLETE"; print ""; print; next } { print }' \
                "$IDEAS_FILE" > "$IDEAS_FILE.tmp" && mv "$IDEAS_FILE.tmp" "$IDEAS_FILE"
            git add "$IDEAS_FILE" && git commit -m "ideas-loop: all ideas complete" \
                || true
            git push --quiet || true
        fi
        break
    fi

    idea=$(next_idea_id || true)
    log "iteration $iteration | actionable=$count | next=${idea:-(unknown)}"

    # --- build prompt ---
    tmp_prompt=$(mktemp -t ideas-loop-prompt.XXXXXX)
    cat "$PROMPT_FILE" > "$tmp_prompt"
    echo "" >> "$tmp_prompt"
    echo "---" >> "$tmp_prompt"
    echo "" >> "$tmp_prompt"
    echo "## Current research-ideas.md contents" >> "$tmp_prompt"
    echo "" >> "$tmp_prompt"
    cat "$IDEAS_FILE" >> "$tmp_prompt"

    if [[ "$DRY_RUN" -eq 1 ]]; then
        log "DRY RUN — would launch claude with prompt in $tmp_prompt"
        log "  (prompt size: $(wc -c < "$tmp_prompt") bytes)"
        rm -f "$tmp_prompt"
        sleep "$COOLDOWN"
        continue
    fi

    # --- run claude ---
    session_log="$LOG_DIR/ideas-iter-$(date +%Y%m%d-%H%M%S)-iter${iteration}.log"
    log "launching claude for iteration $iteration, log=$session_log"

    # env -u CLAUDECODE: we are spawning claude from a non-claude shell.
    # --print: non-interactive
    # --dangerously-skip-permissions: autonomous; matches other research loops
    if env -u CLAUDECODE claude --print \
           --dangerously-skip-permissions \
           --verbose \
           < "$tmp_prompt" \
           > "$session_log" 2>&1; then
        log "claude session $iteration exited cleanly"
    else
        rc=$?
        log "claude session $iteration exited with code $rc (see $session_log)"
    fi
    rm -f "$tmp_prompt"

    # --- sync git again to capture anything the session pushed ---
    git pull --rebase --quiet 2>> "$LOG_FILE" || true
    git push --quiet 2>> "$LOG_FILE" || true

    log "iteration $iteration complete, sleeping ${COOLDOWN}s"
    sleep "$COOLDOWN"
done

log "ideas-loop stopped after $iteration iteration(s)"
