param(
    [string]$RepoName = "proj-semestriel-2",
    [string]$GitHubUser = "EyaJarroudi"
)

Write-Host "Preparing to push workspace to GitHub repo: $GitHubUser/$RepoName"

# Initialize git repo if missing
if (-not (Test-Path -Path .git)) {
  git init
  Write-Host "Initialized new git repository."
} else {
  Write-Host "Git repository already initialized."
}

# Ensure main branch exists
git checkout -B main

# Stage and commit
git add -A
$commitMsg = "chore: import project workspace"
# Only commit if there are changes staged
if (-not (git diff --cached --quiet)) {
  git commit -m $commitMsg
  Write-Host "Committed changes: $commitMsg"
} else {
  Write-Host "No changes to commit."
}

# Attempt to create repo via gh if available
if (Get-Command gh -ErrorAction SilentlyContinue) {
  Write-Host "gh CLI found — creating repo on GitHub (if it doesn't exist) and pushing..."
  gh repo create $GitHubUser/$RepoName --public --source=. --remote=origin --push --confirm
  if ($LASTEXITCODE -eq 0) { Write-Host "Pushed to https://github.com/$GitHubUser/$RepoName" }
  else { Write-Host "gh command failed — check output above." }
} else {
  Write-Host "gh CLI not found. Creating remote and pushing (you must have permissions to push to the account)."
  $remoteUrl = "https://github.com/$GitHubUser/$RepoName.git"
  # Add remote if missing
  if (-not (git remote | Select-String origin)) {
    git remote add origin $remoteUrl
    Write-Host "Added remote origin -> $remoteUrl"
  } else {
    Write-Host "Remote 'origin' already exists."
  }
  git branch -M main
  Write-Host "Run the next command to push (you may be prompted for credentials):"
  Write-Host "  git push -u origin main"
}

Write-Host "Done. If pushing failed, authenticate with GitHub (or install and login with gh: 'gh auth login')."