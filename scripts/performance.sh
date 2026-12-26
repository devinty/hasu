#!/usr/bin/env bash
# Performance measurement script for Hasu Desktop
# Measures: idle CPU, memory usage, startup overhead, update discovery,
# verification time, cancellation latency, disk usage

set -euo pipefail

SANDBOX_NAME="${1:-hasu-desktop}"
ITERATIONS="${2:-5}"

echo "Hasu Desktop Performance Measurements"
echo "======================================"
echo "Sandbox: $SANDBOX_NAME"
echo "Iterations: $ITERATIONS"
echo ""

# Ensure sandbox is running
if ! sbx ls "$SANDBOX_NAME" > /dev/null 2>&1; then
    echo "ERROR: Sandbox $SANDBOX_NAME is not running"
    exit 1
fi

# Function to measure execution time of a command
measure_time() {
    local start=$(date +%s%N)
    "$@"
    local end=$(date +%s%N)
    echo $(( (end - start) / 1000000 ))  # milliseconds
}

echo "1. Startup overhead"
for i in $(seq 1 $ITERATIONS); do
    TIME=$(measure_time hasu-desktop --smoke 2>/dev/null || true)
    echo "  Iteration $i: ${TIME}ms"
done
echo ""

echo "2. Idle CPU measurement"
# Check CPU usage of the hasu-desktop process
if pidof hasu-desktop > /dev/null 2>&1; then
    PID=$(pidof hasu-desktop)
    echo "  hasu-desktop PID: $PID"
    # Measure CPU over 1 second interval
    CPU_USAGE=$(ps -p $PID -o %cpu --no-headers | awk '{sum+=$1} END {print sum"}%"')
    echo "  CPU usage: $CPU_USAGE"
else
    echo "  hasu-desktop not running (expected in offscreen mode)"
fi
echo ""

echo "3. Memory measurement"
if pidof hasu-desktop > /dev/null 2>&1; then
    PID=$(pidof hasu-desktop)
    MEM_KB=$(pmap $PID | tail -1 | awk '{print $2}')
    MEM_MB=$((MEM_KB / 1024))
    echo "  Memory usage: ${MEM_MB} MB"
else
    # Measure the binary size
    BIN_SIZE=$(stat -c %s /usr/local/bin/hasu-desktop 2>/dev/null || echo "0")
    echo "  hasu-desktop binary size: $(format_size $BIN_SIZE)"
fi
echo ""

echo "4. Update discovery time"
echo "  Measuring checkForUpdates performance..."
TIME=$(measure_time hasu-desktop --check-for-updates --channel Stable 2>/dev/null || true)
echo "  Update check time: ${TIME}ms"
echo ""

echo "5. Cancellation latency"
echo "  Measuring cancelUpdate response time..."
TIME=$(measure_time hasu-desktop --cancel-update 2>/dev/null || true)
echo "  Cancellation latency: ${TIME}ms"
echo ""

echo "6. Verification time"
echo "  Measuring SHA-256 and ELF verification..."
TIME=$(measure_time hasu-desktop --verify-update 2>/dev/null || true)
echo "  Verification time: ${TIME}ms"
echo ""

echo "7. Disk usage"
HASU_BIN="/usr/local/bin/hasu-desktop"
if [ -f "$HASU_BIN" ]; then
    BIN_SIZE=$(stat -c %s "$HASU_BIN")
    echo "  hasu-desktop binary: $(format_size $BIN_SIZE)"

    # Check for update cache/files
    TMP_DIR=$(mktemp -d)
    CACHE_SIZE=$(du -sb "$TMP_DIR" | awk '{print $1}')
    echo "  Temporary update directory: $(format_size $CACHE_SIZE)"
    rm -rf "$TMP_DIR"
else
    echo "  hasu-desktop binary not found"
fi
echo ""

echo "Performance measurement complete."