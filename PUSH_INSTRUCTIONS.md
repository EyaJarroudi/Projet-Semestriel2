Steps to push this workspace to GitHub (quick):

1. Prefer PowerShell (Windows). Open PowerShell in the workspace root.

2. If you have the GitHub CLI (`gh`) and are logged in, run:

   .\scripts\push_to_github.ps1 -RepoName "proj-semestriel-2" -GitHubUser "EyaJarroudi"

   This will create the repo on GitHub and push the current branch.

3. If you don't have `gh`, run the script anyway — it will initialize git and commit, and then instruct you to run:

   git push -u origin main

   If the remote doesn't exist yet, create the repository manually on https://github.com/EyaJarroudi (use the repo name `proj-semestriel-2`), then run the push command above.

4. Troubleshooting:
   - If `git push` fails with authentication errors, either:
     - Install and log in with `gh` (`gh auth login`), or
     - Create a personal access token and use it for `https` pushes, or
     - Configure SSH keys and use the `git@github.com:` remote URL.

5. After pushing, open https://github.com/EyaJarroudi/proj-semestriel-2 to verify files.

If you want, I can attempt to run the git commands here, but I cannot authenticate to your GitHub account — you must run the push locally or ensure `gh` is logged in on this machine.
