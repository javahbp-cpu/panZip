"""Check the versions pinned by prepare.ps1 against public upstream GitHub data."""
import json
import os
import re
import sys
from pathlib import Path
from urllib.request import Request, urlopen

PREPARE = Path(__file__).with_name('prepare.ps1')
PIN = re.compile(r"Get-PanZipDependency '[^']+' 'https://(?:codeload\.)?github\.com/"
                 r"([\w.-]+/[\w.-]+)/(?:tar\.gz/refs/tags|releases/download)/"
                 r"(v?\d+(?:\.\d+)*)(?:/[^']+)?' '[0-9a-fA-F]{64}'")


def pins(script):
    # 构建仍由 prepare.ps1 验证每个下载件的 SHA-256。这里直接复用其版本，不另存副本。
    result = {}
    lines = [s.strip() for s in script.splitlines() if re.search(r'=\s*Get-PanZipDependency\b', s)]
    for line in lines:
        m = PIN.fullmatch(line.split('=', 1)[1].strip())
        if not m:
            raise ValueError('Unrecognized dependency URL or SHA-256 in prepare.ps1')
        repo, tag = m.groups()
        if result.setdefault(repo, tag) != tag:
            raise ValueError(f'Conflicting versions for {repo}')
    if not result or not {'ip7z/7zip', 'lz4/lz4', 'google/brotli', 'ibireme/yyjson',
                          'ebiggers/libdeflate', 'mstorsjo/llvm-mingw'} <= result.keys():
        raise ValueError('Missing pinned dependency, review prepare.ps1')
    return result


def version(tag):
    if not re.fullmatch(r'v?\d+(?:\.\d+)*', tag):
        raise ValueError('Unknown version format')
    parts = list(map(int, tag.lstrip('v').split('.')))
    while parts and parts[-1] == 0:
        parts.pop()
    return tuple(parts)


def matches(tag, expression):
    # 只自动判断明确的数字版本范围。复杂规则留给维护者核对。
    current = version(tag)
    for term in expression.split(','):
        match = re.fullmatch(r'\s*(<=|>=|<|>|==|=)?\s*(v?\d+(?:\.\d+)*)\s*', term)
        if not match:
            return None
        op, bound = match.groups()
        other = version(bound)
        if not {'<': current < other, '<=': current <= other, '>': current > other,
                '>=': current >= other}.get(op, current == other):
            return False
    return True


def get(path):
    request = Request('https://api.github.com/repos/' + path, headers={'Accept': 'application/vnd.github+json'})
    if os.environ.get('GITHUB_TOKEN'):
        request.add_unredirected_header('Authorization', 'Bearer ' + os.environ['GITHUB_TOKEN'])
    with urlopen(request, timeout=20) as response:
        return json.load(response)


def review(repo, tag):
    latest = get(repo + '/releases/latest')['tag_name']
    if version(latest) > version(tag):
        print(f'::notice::{repo} {tag} — newer release https://github.com/{repo}/releases/latest')
    else:
        print(f'{repo} {tag} (upstream {latest})')
    page = 1
    needs_review = False
    while True:
        reports = get(f'{repo}/security-advisories?state=published&per_page=100&page={page}')
        for item in reports:
            if item.get('withdrawn_at'):
                continue
            advisory = item['ghsa_id']
            if not re.fullmatch(r'GHSA-[a-z0-9-]+', advisory):
                raise ValueError('Invalid advisory identifier')
            verdicts = [matches(tag, v.get('vulnerable_version_range') or '')
                        for v in item.get('vulnerabilities') or []]
            if verdicts and all(v is False for v in verdicts):
                continue
            reason = 'version in range' if True in verdicts else 'range needs manual review'
            print(f'::warning::{repo} {tag} ({reason}), verify applicability at '
                  f'https://github.com/{repo}/security/advisories/{advisory}')
            needs_review = True
        if len(reports) < 100:
            return needs_review
        page += 1


if __name__ == '__main__':
    dependencies = pins(PREPARE.read_text(encoding='utf8'))
    if sys.argv[1:] == ['--pins']:
        print('Pinned source URLs, versions and digest format PASS', dependencies)
        sys.exit(0)
    if sys.argv[1:]:
        sys.exit('Usage: python src/check_dependencies.py [--pins]')
    failed = False
    for repo, tag in dependencies.items():
        try:
            failed |= review(repo, tag)
        except (OSError, ValueError, KeyError, TypeError) as error:
            print(f'::error::{repo} upstream check incomplete ({type(error).__name__})')
            failed = True
    if failed:
        sys.exit('Upstream review required. A version match alone does not establish product impact.')
    print('No matching published upstream GitHub repository advisories.')
