# Repository settings for the agentic-development-workflow integration.
# https://github.com/mfrancza/agentic-development-workflow/blob/v0.5.0/docs/adopting.md
#
# Pinned to an exact release. Before 1.0 a minor release can change the caller
# contract, so upgrade deliberately: read the release notes, then change every
# `v0.5.0` here and in .github/workflows/ (uses:, helpers-ref:, image tags) in
# one commit.
#
# Usage (state is local and gitignored):
#   cd terraform
#   export GITHUB_TOKEN=$(gh auth token)   # needs `repo` scope, repo admin
#   terraform init && terraform plan && terraform apply

terraform {
  required_version = ">= 1.7.0" # import blocks with for_each

  required_providers {
    github = {
      source  = "integrations/github"
      version = "~> 6.2"
    }
  }
}

provider "github" {
  owner = "mfrancza"
}

locals {
  developer_bot = "mfrancza-developer-agent[bot]"
  reviewer_bot  = "mfrancza-reviewer-agent[bot]"
}

# Adopt the existing repository and its pre-existing labels on first apply.
import {
  to = github_repository.this
  id = "lyrebird"
}

# `draft` was created by hand on 2026-12-03, before the first apply.
import {
  for_each = toset(["bug", "enhancement", "question", "draft"])
  to       = module.labels.github_issue_label.automation[each.key]
  id       = "lyrebird:${each.key}"
}

# Mirrors the current settings; only adopted so modules can reference it.
resource "github_repository" "this" {
  name        = "lyrebird"
  description = "DIY Neural Network Audio FX Modeling"
  visibility  = "public"

  has_issues   = true
  has_wiki     = true
  has_projects = true

  allow_merge_commit     = true
  allow_squash_merge     = true
  allow_rebase_merge     = true
  delete_branch_on_merge = false

  lifecycle {
    prevent_destroy = true
  }
}

module "labels" {
  source     = "git::https://github.com/mfrancza/agentic-development-workflow.git//terraform/modules/labels?ref=v0.5.0"
  repository = github_repository.this.name
}

module "agent_vars" {
  source          = "git::https://github.com/mfrancza/agentic-development-workflow.git//terraform/modules/agent-vars?ref=v0.5.0"
  repository      = github_repository.this.name
  agent_allowlist = ["mfrancza", "mfrancza-s-claude-code[bot]", local.developer_bot, local.reviewer_bot]
  default_model   = "sonnet"
  admin_assignees = ["mfrancza"]
  code_reviewers  = ["mfrancza"]
  auto_trigger_agents = {
    groom     = false
    design    = true
    developer = true
    review    = true
  }
  # Failing checks the fix-checks agent may respond to on its own PRs. These
  # are check-run names (job names in the workflows agent-fix-checks.yml
  # listens to), not workflow names.
  # An empty list disables fix-checks. `vst-ui-snapshots` is the job added by
  # the UI snapshot tool (issue #35). `build-windows` and `build-linux` come from
  # build-vst.yml, which agent-fix-checks.yml must also list under workflow_run.
  fix_checks_allow = ["python-checks", "vst-checks", "pi-checks", "vst-ui-snapshots", "build-windows", "build-linux"]
}

module "branch_protection" {
  source     = "git::https://github.com/mfrancza/agentic-development-workflow.git//terraform/modules/branch-protection?ref=v0.5.0"
  repository = github_repository.this.name
}

module "security" {
  source     = "git::https://github.com/mfrancza/agentic-development-workflow.git//terraform/modules/security?ref=v0.5.0"
  repository = github_repository.this.name
}

module "actions_policy" {
  source     = "git::https://github.com/mfrancza/agentic-development-workflow.git//terraform/modules/actions-policy?ref=v0.5.0"
  repository = github_repository.this.name
  # Every non-GitHub-owned action must be listed here and SHA-pinned in the
  # workflow YAML. Update both together when bumping an action.
  patterns_allowed = [
    # Any ref, so changing the pinned release never needs a policy change.
    # The actions entry is only needed if the fix-checks polling stub is added.
    "mfrancza/agentic-development-workflow/.github/workflows/*@*",
    "mfrancza/agentic-development-workflow/.github/actions/*@*",
    "dorny/paths-filter@0e4a8c6effa4802afeda77dc8d303f8176d7dfad",
    "microsoft/setup-msbuild@6fb02220983dee41ce7ae257b6f4d8f9bf5ed4ce",
    "pypa/gh-action-pypi-publish@dc37677b2e1c63e2034f94d8a5b11f265b73ba33",
    "softprops/action-gh-release@3bb12739c298aeb8a4eeaf626c5b8d85266b0e65",
  ]
}
