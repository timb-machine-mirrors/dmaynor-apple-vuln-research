Apple's security policy for pull requests relies on branch protection, automated testing, and strict access controls to prevent unauthorized code from being merged into stable branches. The company uses Xcode Cloud to run automated builds and tests on every pull request, ensuring that changes do not introduce errors before they can be merged.
To maintain a secure development pipeline, Apple's pull request policies and best practices include:
Automated status checks Apple requires successful Xcode Cloud builds or specific actions, such as archiving, to pass before a pull request can be merged. This prevents merging pull requests that contain errors and ensures that the target branch only receives verified changes.
Restricting untrusted code execution Automatically processing pull requests from external forks is a significant security risk because it allows attackers to execute arbitrary code on continuous integration runners. To mitigate this, Apple's Xcode Cloud integrates with source code management providers to enforce branch protection features and prevent unauthorized merges.
Manual security reviews Developers must manually review pull requests to catch vulnerabilities that automated scans might miss. This includes checking for changes to authentication logic, dependency updates, input handling, and the exposure of sensitive secrets or API keys.
Least-privilege access Workflows should be configured to run with the minimum necessary permissions. For example, using standard pull request triggers prevents untrusted forks from accessing the target repository's secrets or gaining write permissions.# 

## Supported Versions

Use this section to tell people about which versions of your project are
currently being supported with security updates.

| Version | Supported          |
| ------- | ------------------ |
| 5.1.x   | :white_check_mark: |
| 5.0.x   | :x:                |
| 4.0.x   | :white_check_mark: |
| < 4.0   | :x:                |

## Reporting a Vulnerability

Use this section to tell people how to report a vulnerability.

Tell them where to go, how often they can expect to get an update on a
reported vulnerability, what to expect if the vulnerability is accepted or
declined, etc.
