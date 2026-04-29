#!/usr/bin/env bash
REPO_NAME=${1:-proj-semestriel-2}
GITHUB_USER=${2:-EyaJarroudi}

echo "Preparing to push workspace to GitHub repo: $GITHUB_USER/$REPO_NAME"

if [ ! -d .git ]; then
  git init
  echo "Initialized new git repository."
else
  echo "Git repository already initialized."
fi

git checkout -B main

git add -A
if ! git diff --cached --quiet; then
  git commit -m "chore: import project workspace"
  echo "Committed changes"
else
  echo "No changes to commit."
fi

if command -v gh >/dev/null 2>&1; then
  echo "gh CLI found — creating repo on GitHub (if it doesn't exist) and pushing..."
  gh repo create "$GITHUB_USER/$REPO_NAME" --public --source=. --remote=origin --push --confirm
  echo "If gh returned an error, check the output above."
else
  echo "gh CLI not found. Adding remote and instructing push."
  REMOTE_URL="https://github.com/${GITHUB_USER}/${REPO_NAME}.git"
  if ! git remote | grep -q origin; then
    git remote add origin "$REMOTE_URL"
    echo "Added remote origin -> $REMOTE_URL"
  else
    echo "Remote 'origin' already exists."
  fi
  echo "Run: git push -u origin main"
fi

echo "Done. If pushing failed, authenticate with GitHub or install and login with 'gh auth login'."