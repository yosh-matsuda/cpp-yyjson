#!/usr/bin/env bash
# Prints when the full test matrix last passed for a commit, or nothing if it never did or a later run failed.
# usage: full-passed.sh <owner/repo> <commit> [job]
# A run for a pull request does not count, because the pull request can change the workflow.
set -euo pipefail

repo=$1
commit=$2
job=${3:-full-passed}

checks=$(gh api --method GET "repos/$repo/commits/$commit/check-runs" \
  -f check_name="$job" -f filter=all -F per_page=100 \
  --jq '.check_runs[] | select(.conclusion == "success" and .app.slug == "github-actions")
        | (.html_url // "" | capture("/actions/runs/(?<id>[0-9]+)/").id) as $run
        | [.completed_at, $run] | @tsv')

while IFS=$'\t' read -r passed run; do
  [[ "$passed" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9:]+Z$ ]] || continue
  trusted=$(gh api "repos/$repo/actions/runs/$run" \
    --jq '.path == ".github/workflows/tests.yml" and .event != "pull_request"
          and .conclusion == "success" and .head_repository.full_name == .repository.full_name')
  if [[ "$trusted" == true ]]; then
    failed=$(gh api --method GET "repos/$repo/actions/workflows/tests.yml/runs" \
      -f head_sha="$commit" -f status=failure -F per_page=100 \
      --jq 'any(.workflow_runs[]; .event != "pull_request" and .updated_at > "'"$passed"'")')
    if [[ "$failed" == false ]]; then echo "$passed"; fi
    break
  fi
done < <(sort -r <<< "$checks")
