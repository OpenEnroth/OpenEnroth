#!/bin/bash

# Reruns the failed jobs of a GitHub Actions run if GitHub cancelled every one of them for want of a runner.

set -euo pipefail

if [[ $# -lt 2 ]]; then
    echo "Usage: $0 <owner/repo> <run id>"
    exit 1
fi

REPO="$1"
RUN_ID="$2"

RUN=$(gh api "repos/$REPO/actions/runs/$RUN_ID" \
    --jq '"\(.status) \(.run_attempt) \(.head_sha) \(.head_repository.full_name) \(.head_branch)"')
read -r STATUS ATTEMPT HEAD_SHA HEAD_REPO HEAD_BRANCH <<< "$RUN"
if [[ "$STATUS" != completed ]]; then
    echo "Run $RUN_ID is $STATUS."
    exit 0
fi

# Rerunning a superseded commit would cancel the newer PR run through their shared concurrency group, or overwrite
# newer nightly files.
BRANCH_PATH=$(jq -rn --arg branch "$HEAD_BRANCH" '$branch | @uri')
BRANCH_SHA=$(gh api "repos/$HEAD_REPO/branches/$BRANCH_PATH" --jq .commit.sha || true)
if [[ "$BRANCH_SHA" != "$HEAD_SHA" ]]; then
    echo "$HEAD_REPO:$HEAD_BRANCH is no longer at $HEAD_SHA."
    exit 0
fi

JOBS=$(gh api --paginate "repos/$REPO/actions/runs/$RUN_ID/attempts/$ATTEMPT/jobs" \
    --jq '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped") | "\(.id) \(.conclusion) \(.name)"')
if [[ -z "$JOBS" ]]; then
    exit 0
fi

while read -r JOB_ID CONCLUSION JOB_NAME; do
    # GitHub cancels a job it couldn't find a hosted runner for, and says so only in an annotation.
    MESSAGES=$(gh api "repos/$REPO/check-runs/$JOB_ID/annotations" --jq '.[].message')
    if [[ "$CONCLUSION" != cancelled || "$MESSAGES" != *'was not acquired by Runner'* ]]; then
        echo "Not rerunning, $JOB_NAME ended as $CONCLUSION."
        exit 0
    fi
    echo "$JOB_NAME never got a runner."
done <<< "$JOBS"

gh run rerun "$RUN_ID" --failed -R "$REPO"
