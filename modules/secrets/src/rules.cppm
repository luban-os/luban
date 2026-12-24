// luban.secrets.rules: what is a secret in text, as data: a TOML text in the form of a person's secrets.toml, which adds to it.
export module luban.secrets.rules;

import std;

export namespace luban {

inline constexpr std::string_view kSecrets = R"toml(
# A key known by how it begins: `least` is its length at the shortest, the beginning with it. `after` is a word that
# stands before it and is no part of it, `header` the name of a header that stands before that word on its line. `of`
# says what the key is made of: "capitals", a word of exactly `least` capitals and digits; "base64".
form = [
    { kind = "anthropic",    begins = "sk-ant-",     least = 24 },
    { kind = "openai",       begins = "sk-",         least = 20 },
    { kind = "github",       begins = "ghp_",        least = 36 },
    { kind = "github",       begins = "gho_",        least = 36 },
    { kind = "github",       begins = "ghu_",        least = 36 },
    { kind = "github",       begins = "ghs_",        least = 36 },
    { kind = "github",       begins = "ghr_",        least = 36 },
    { kind = "github",       begins = "github_pat_", least = 30 },
    { kind = "gitlab",       begins = "glpat-",      least = 26 },
    { kind = "slack",        begins = "xoxb-",       least = 20 },
    { kind = "slack",        begins = "xoxa-",       least = 20 },
    { kind = "slack",        begins = "xoxp-",       least = 20 },
    { kind = "slack",        begins = "xoxr-",       least = 20 },
    { kind = "slack",        begins = "xoxs-",       least = 20 },
    { kind = "aws",          begins = "AKIA",        least = 20, of = "capitals" },
    { kind = "aws",          begins = "ASIA",        least = 20, of = "capitals" },
    { kind = "google",       begins = "AIza",        least = 39 },
    { kind = "google",       begins = "ya29.",       least = 30 },
    { kind = "huggingface",  begins = "hf_",         least = 34 },
    { kind = "npm",          begins = "npm_",        least = 36 },
    { kind = "pypi",         begins = "pypi-",       least = 40 },
    { kind = "sendgrid",     begins = "SG.",         least = 50 },
    { kind = "stripe",       begins = "sk_live_",    least = 24 },
    { kind = "stripe",       begins = "rk_live_",    least = 24 },
    { kind = "stripe",       begins = "sk_test_",    least = 24 },
    { kind = "digitalocean", begins = "dop_v1_",     least = 40 },
    { kind = "shopify",      begins = "shpat_",      least = 32 },
    { kind = "jwt",          begins = "eyJ",         least = 36 },
    { kind = "bearer",       after = "Bearer ",       least = 20 },
    { kind = "basic",        after = "Basic ",        least = 16, header = "authorization", of = "base64" },
]
# A value under a name that ends in one of these, in any case, `-` read as `_`.
names = ["token", "apikey", "api_key", "secret", "secret_key", "secretkey", "access_key", "accesskey", "private_key",
         "privatekey", "password", "passwd", "passphrase", "_pwd", "_auth", "authtoken", "credential", "credentials"]
# The same, for a line as of a shell or a file of variables (`NAME=value`) alone.
env_names = ["_pass"]
# Such a line alone, and a weak sign: much that is no secret is named so. A value that is a name or a number stays.
weak_names = ["_key"]
# Of the names above, those whose value a program makes: it has no spaces, and a name as code writes one (`response2`)
# is not it. What stands under the others a person may have made of words: without quotes it ends with its line.
made_names = ["token", "key"]
)toml";

}  // namespace luban
