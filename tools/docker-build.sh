#!/usr/bin/env bash
# Build FinanceDashboard in Docker using the options in .env.
# See docs/docker-build.md.
#
#   ./tools/docker-build.sh                # check requirements, build the image if needed, then the app
#   ./tools/docker-build.sh --no-image     # skip the image step (faster when only code changed)
#   ./tools/docker-build.sh --skip-checks  # don't run the requirement check (overrides CHECK_REQUIREMENTS)
#   ./tools/docker-build.sh --force        # build even if the check fails (overrides FORCE_BUILD)
# (tools/docker-build.ps1 has the same options: -NoImage, -SkipChecks, -Force.)
#
# Result: dist/<TARGET>-<LINK_MODE>-<build type>/
# Logs:   logs/docker-build/<yyyy-mm-dd_HH-MM-SS>_<TARGET>-<LINK_MODE>-<build type>/
#           summary.txt, env.txt, requirements.log, image.log, container.log,
#           configure.log, build.log, deploy.log (see tools/docker-build.ps1)
set -euo pipefail
cd "$(dirname "$0")/.." || exit 2
ROOT="$(pwd)"

NO_IMAGE=0; SKIP_CHECKS=0; FORCE_ARG=0
for a in "$@"; do
    case "$a" in
        --no-image)    NO_IMAGE=1 ;;
        --skip-checks) SKIP_CHECKS=1 ;;
        --force)       FORCE_ARG=1 ;;
        *) echo "unknown option: $a" >&2; exit 2 ;;
    esac
done

if [[ ! -f .env ]]; then
    cp .env.example .env
    echo "Created .env from .env.example - edit it to change target / link mode."
fi
ENV_FILE=.env
env_value() { # env_value KEY - the value of KEY in the env file, read as Docker Compose reads it:
    # the last line of KEY wins; a value in quotes is the text between them; a
    # value without quotes stops at " #" (a comment) and has no spaces at its ends.
    local line v
    line="$(grep -E "^[[:space:]]*$1[[:space:]]*=" "${ENV_FILE}" | tail -1 | tr -d '\r')" || true
    v="${line#*=}"
    v="${v#"${v%%[![:space:]]*}"}"
    case "${v}" in
        \"*) v="${v#\"}"; v="${v%%\"*}" ;;
        \'*) v="${v#\'}"; v="${v%%\'*}" ;;
        *)   v="$(sed -e 's/[[:space:]]#.*$//' -e 's/[[:space:]]*$//' <<<"${v}")" ;;
    esac
    printf '%s' "${v}"
}
opt() { # opt KEY DEFAULT
    local v
    v="$(env_value "$1")"
    echo "${v:-$2}"
}
TARGET="$(opt TARGET windows)"; LINK="$(opt LINK_MODE shared)"; BUILD_TYPE="$(opt BUILD_TYPE Release)"
# true / false in any case ("False", "TRUE"), as tools/docker-build.ps1 reads them.
check_opt="$(opt CHECK_REQUIREMENTS true)"; force_opt="$(opt FORCE_BUILD false)"
DO_CHECK=1; case "${check_opt,,}" in false|0|no|off) DO_CHECK=0 ;; esac
FORCE=0;    case "${force_opt,,}" in true|1|yes|on) FORCE=1 ;; esac
(( SKIP_CHECKS )) && DO_CHECK=0
(( FORCE_ARG )) && FORCE=1

# ── .env is the only source of the options ───────────────────────────────────
# Docker Compose lets a variable of the shell win over .env. Then an exported
# TARGET would build another variant than the one this script checks and logs.
# So give Compose the values read here, and remove from the environment the
# options that .env does not set (Compose then uses its defaults).
for key in QT_VERSION LLVM_MINGW_VERSION BUILD_JOBS QT_BUILD_JOBS HOST_UID HOST_GID; do
    if grep -qE "^[[:space:]]*${key}[[:space:]]*=" .env; then export "${key}=$(env_value "${key}")"
    else unset "${key}"; fi
done
export TARGET="${TARGET}" LINK_MODE="${LINK}" BUILD_TYPE="${BUILD_TYPE}"

# ── Run log folder ───────────────────────────────────────────────────────────
VARIANT="${TARGET}-${LINK}-${BUILD_TYPE,,}"
RUN_NAME="$(date '+%Y-%m-%d_%H-%M-%S')_${VARIANT}"
RUN_DIR="${ROOT}/logs/docker-build/${RUN_NAME}"
mkdir -p "${RUN_DIR}"
cp .env "${RUN_DIR}/env.txt"
SUMMARY="${RUN_DIR}/summary.txt"
printf 'FinanceDashboard Docker build %s\nTARGET=%s LINK_MODE=%s BUILD_TYPE=%s CHECK_REQUIREMENTS=%s FORCE_BUILD=%s\n\n' \
    "${RUN_NAME}" "${TARGET}" "${LINK}" "${BUILD_TYPE}" "${DO_CHECK}" "${FORCE}" > "${SUMMARY}"
echo "Logs: logs/docker-build/${RUN_NAME}"

step() { # step NAME LOGFILE CMD... — run, tee to the log, record result + duration
    local name="$1" logf="$2"; shift 2
    local start=${SECONDS} code=0
    if [[ -n "${logf}" ]]; then "$@" 2>&1 | tee -a "${logf}" || code=$?
    else "$@" || code=$?; fi
    local d=$((SECONDS - start))
    printf '%-14s %-8s %02d:%02d:%02d\n' "${name}" "$([[ ${code} -eq 0 ]] && echo OK || echo "FAIL(${code})")" \
        $((d / 3600)) $((d % 3600 / 60)) $((d % 60)) >> "${SUMMARY}"
    return "${code}"
}

# ── 1. Requirement check ─────────────────────────────────────────────────────
if (( DO_CHECK )); then
    if ! step requirements "" ./tools/check-requirements.sh --log-file "${RUN_DIR}/requirements.log"; then
        if (( FORCE )); then
            echo "Requirement check failed - continuing anyway (FORCE_BUILD / --force)."
            echo "               (continued: FORCE_BUILD)" >> "${SUMMARY}"
        else
            echo "Stopped: requirement check failed. Fix the FAIL lines, or set FORCE_BUILD=true / use --force." | tee -a "${SUMMARY}" >&2
            exit 1
        fi
    fi
else
    echo "requirements   SKIPPED (CHECK_REQUIREMENTS=false / --skip-checks)" >> "${SUMMARY}"
fi

# ── Output folders ───────────────────────────────────────────────────────────
# Docker makes a missing bind-mount folder as root. With HOST_UID set, the
# build then cannot write to it. So make the folders first, as this user.
mkdir -p build-docker dist

# ── 2. Toolchain image ───────────────────────────────────────────────────────
if (( ! NO_IMAGE )); then
    step image "${RUN_DIR}/image.log" docker compose build builder \
        || { echo "docker compose build failed - see logs/docker-build/${RUN_NAME}/image.log" >&2; exit 1; }
fi

# ── 3. App build (configure / build / deploy inside the container) ──────────
export RUN_LOG_DIR="docker-build/${RUN_NAME}"
step app "${RUN_DIR}/container.log" docker compose run --rm -T builder \
    || { echo "build failed - see logs/docker-build/${RUN_NAME}/" >&2; exit 1; }
printf '\nResult: dist/%s/\n' "${VARIANT}" >> "${SUMMARY}"
echo "Done: dist/${VARIANT}/  (logs: logs/docker-build/${RUN_NAME})"
