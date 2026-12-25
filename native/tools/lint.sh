#!/usr/bin/env bash
# Luban's rules (AGENTS.md), checked on every push before the builds:
#   layers   a module imports the standard library, mcpp-index's libraries, the specifications, base's
#            and ohal's modules and its own: never xlings.* (Luban runs xlings, D72) or the desktop's
#   compat   what exists only for a released older part is in os/compat (luban::compat): no frozen
#            edition name (subos:luban-*) elsewhere
#   headers  a C header is read only in a binding: a library's or adapter's native unit (*/*/src/native),
#            the app's window (os/window/src: SDL, Dear ImGui), a hypervisor's binding (os/vm/src/native);
#            nowhere a preprocessor branch
#   privacy  nothing identifies a person (no personal paths or emails); `privacy-ok: <why>` for a line
#            that must
set -euo pipefail
cd "$(dirname "$0")/.."
fail=0

own="$(grep -rhoE '^export module [A-Za-z0-9_.]+' --include='*.cppm' --include='*.cpp' . | awk '{print $3}' | tr -d ';' | sort -u)"
while IFS=: read -r file line rest; do
  module="$(sed -E 's/^[[:space:]]*(export[[:space:]]+)?import[[:space:]]+([A-Za-z0-9_.:]+).*/\2/' <<<"$rest")"
  case "$module" in xlings|xlings.*|xdesk|xdesk.*) ;; *) continue ;; esac
  grep -qxF "$module" <<<"$own" && continue
  echo "layers: $file:$line imports $module, which Luban does not link (it runs xlings and takes the desktop from the index)"; fail=1
done < <(grep -rnE --include='*.cpp' --include='*.cppm' '^[[:space:]]*(export[[:space:]]+)?import[[:space:]]+[A-Za-z0-9_.:]+;' . | grep -v '^\./target/')

bind='^\./([^/]+/[^/]+/src/native/|os/window/src/|os/vm/src/native/|tests/)'
hits="$(grep -rnE --include='*.cpp' --include='*.cppm' --include='*.mm' '^[[:space:]]*#[[:space:]]*(include|if|ifdef|ifndef|elif|define)\b' . \
        | grep -v '^\./target/' | grep -vE "$bind" || true)"
if [[ -n "$hits" ]]; then echo "headers: a header or preprocessor branch outside the binding units:"; echo "$hits"; fail=1; fi

hits="$(grep -rn --include='*.cpp' --include='*.cppm' '"subos:luban-' . | grep -v '^\./os/compat/' | grep -v '^\./tests/' | grep -v '^\./target/' || true)"
if [[ -n "$hits" ]]; then echo "compat: a frozen edition name outside os/compat (use luban::compat):"; echo "$hits"; fail=1; fi

allowed_home='([a-z]|user|runner|xlings|you|alice|bob|carol|hm|me|demo|dev|example|vagrant|root|someone|USER|xtest|builder|ubuntu|ci|test|admin|<[^>]*>|\$[A-Za-z_{(]+)'
pat="(?<![A-Za-z0-9_./-])/home/(?!${allowed_home}/)[a-z][a-z0-9_-]*/|(?<![A-Za-z0-9_.-])/Users/(?!${allowed_home}/|Shared/)[A-Za-z][A-Za-z0-9_-]*/|[A-Za-z0-9._%+-]+@(gmail|qq|163|126|outlook|hotmail|yahoo|foxmail|icloud)\\.com"
hits="$(git ls-files -z | xargs -0 grep -nIP -- "$pat" 2>/dev/null | grep -v 'privacy-ok:' | grep -v '^tools/lint.sh:' || true)"
if [[ -n "$hits" ]]; then echo "privacy: these lines identify a person:"; echo "$hits"; fail=1; fi

for extra in lint_compat lint_i18n lint_env_reads; do bash "tools/$extra.sh" || fail=1; done

[[ $fail == 0 ]] && echo "lint: PASS (layers, headers, compat, privacy, words, the app's reads)"
exit $fail
