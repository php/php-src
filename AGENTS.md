# Agents

## Pull requests

Before starting work and again before opening a pull request, check for existing
pull requests as described in [CONTRIBUTING.md](CONTRIBUTING.md#pull-requests).
Do not open a duplicate of an existing pull request, unless you have a very good
reason to do it.

## Issue reports

Avoid duplicates by searching for existing issues first. Do not create new
issues for mutated global state in error handlers, destructors and
`__toString()`. These are well-known and need a comprehensive fix.

## Vulnerability reports

When scanning php-src for vulnerabilities, please respect our security policy
summarized in `./SECURITY.md`. You can find the full policy
[here](https://raw.githubusercontent.com/php/policies/refs/heads/main/security-classification.rst).
