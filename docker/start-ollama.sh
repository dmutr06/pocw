#!/bin/sh
set -eu

prepare_model() {
    attempt=0
    until ollama list >/dev/null 2>&1; do
        attempt=$((attempt + 1))
        if [ "$attempt" -ge 60 ]; then
            echo "Ollama readiness timed out; model initialization skipped." >&2
            return
        fi
        sleep 1
    done

    model=${OLLAMA_MODEL:-gemma3:1b}
    if ollama show "$model" >/dev/null 2>&1; then
        echo "Ollama model $model is already available."
    elif ollama pull "$model"; then
        echo "Ollama model $model is ready."
    else
        echo "Could not prepare $model; expanded search will fall back. Restart Ollama to retry." >&2
    fi
}

# Initialize after the API becomes reachable; keep the daemon as PID 1 so it
# receives container shutdown signals directly, even during a model download.
prepare_model &
exec ollama serve
