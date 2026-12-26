export module boost_m.manifest_check;

import std;

export namespace boost_m::manifest_check {

inline constexpr std::string_view kTemplateRel = "mcpp/mcpp.toml.in";
inline constexpr std::string_view kManifestRel = "mcpp.toml";
inline constexpr std::string_view kIncludePrefix = "##@include";
inline constexpr std::string_view kGeneratedBanner =
    "# GENERATED FILE -- DO NOT EDIT BY HAND.\n"
    "# Source: mcpp/mcpp.toml.in (regenerate via `python3 tools/gen_features.py`).\n"
    "\n";

struct RenderResult {
    bool ok = false;
    std::string content;
    std::string error;
    std::vector<std::string> watched_files;
    std::vector<std::string> watched_globs;
};

struct DriftResult {
    bool ok = false;
    std::string error;
    std::vector<std::string> watched_files;
    std::vector<std::string> watched_globs;
};

} // namespace boost_m::manifest_check

namespace boost_m::manifest_check::detail {

namespace fs = std::filesystem;

inline bool read_binary_file(const fs::path& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return !in.bad();
}

inline std::string normalize_lf(std::string_view raw)
{
    std::string out;
    out.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\r' && i + 1 < raw.size() && raw[i + 1] == '\n') {
            continue;
        }
        out.push_back(raw[i]);
    }
    return out;
}

inline std::vector<std::string_view> split_lines_lf(std::string_view norm)
{
    if (!norm.empty() && norm.back() == '\n') {
        norm.remove_suffix(1);
    }
    std::vector<std::string_view> lines;
    if (norm.empty()) return lines;
    std::size_t pos = 0;
    while (true) {
        const std::size_t nl = norm.find('\n', pos);
        if (nl == std::string_view::npos) {
            lines.push_back(norm.substr(pos));
            break;
        }
        lines.push_back(norm.substr(pos, nl - pos));
        pos = nl + 1;
    }
    return lines;
}

inline bool is_ascii(std::string_view s)
{
    for (char c : s) {
        if (static_cast<unsigned char>(c) >= 0x80) return false;
    }
    return true;
}

inline bool path_filename_to_ascii(const fs::path& filename, std::string& out)
{
    const auto& native = filename.native();
    out.clear();
    out.reserve(native.size());
    for (const auto ch : native) {
        using Unsigned = std::make_unsigned_t<fs::path::value_type>;
        const auto code = static_cast<Unsigned>(ch);
        if (code >= 0x80) return false;
        out.push_back(static_cast<char>(code));
    }
    return true;
}

// Convert a validated single-segment include pattern (`*` / `?` in filename)
// into a glob pattern for `mcpp::rerun_if_changed_glob` (which supports `*`
// and `**`, not `?`). Consecutive `*`/`?` collapse to a single `*` so `??`
// never becomes recursive `**`.
inline std::string to_watch_glob(std::string_view pattern)
{
    std::string out;
    out.reserve(pattern.size());
    bool prev_star = false;
    for (char c : pattern) {
        if (c == '*' || c == '?') {
            if (!prev_star) {
                out.push_back('*');
                prev_star = true;
            }
        } else {
            out.push_back(c);
            prev_star = false;
        }
    }
    return out;
}

inline bool wildcard_match(std::string_view pattern, std::string_view text)
{
    std::size_t pi = 0;
    std::size_t ti = 0;
    std::size_t star_pi = std::string_view::npos;
    std::size_t star_ti = 0;
    while (ti < text.size()) {
        if (pi < pattern.size() && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            ++pi;
            ++ti;
        } else if (pi < pattern.size() && pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            ++pi;
        } else if (star_pi != std::string_view::npos) {
            pi = star_pi + 1;
            ++star_ti;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.size() && pattern[pi] == '*') {
        ++pi;
    }
    return pi == pattern.size();
}

inline bool parse_include_directive(std::string_view line, std::string& pattern, std::string& error)
{
    // Exact syntax: ##@include "<pattern>" where <pattern> has no '"' and is non-empty.
    constexpr std::string_view kExactPrefix = "##@include \"";
    if (!line.starts_with(kExactPrefix) || line.size() <= kExactPrefix.size() + 1 ||
        line.back() != '"') {
        error = "malformed include directive: '" + std::string(line) + "'";
        return false;
    }
    const std::string_view inner =
        line.substr(kExactPrefix.size(), line.size() - kExactPrefix.size() - 1);
    if (inner.empty() || inner.find('"') != std::string_view::npos) {
        error = "malformed include directive: '" + std::string(line) + "'";
        return false;
    }
    pattern.assign(inner);
    return true;
}

inline bool validate_include_pattern(std::string_view pattern,
                                     std::string& dir_rel,
                                     std::string& base,
                                     std::string& error)
{
    if (pattern.empty()) {
        error = "empty include pattern";
        return false;
    }
    if (!is_ascii(pattern)) {
        error = "include pattern must be ASCII-only: " + std::string(pattern);
        return false;
    }
    if (pattern.find('\\') != std::string_view::npos) {
        error = "include pattern must use POSIX '/': " + std::string(pattern);
        return false;
    }
    if (pattern.front() == '/' || pattern.back() == '/') {
        error = "include pattern must be a relative file path: " + std::string(pattern);
        return false;
    }
    if (pattern.find("**") != std::string_view::npos) {
        error = "recursive '**' wildcard is not supported: " + std::string(pattern);
        return false;
    }

    std::size_t pos = 0;
    while (true) {
        const std::size_t slash = pattern.find('/', pos);
        const std::string_view seg = (slash == std::string_view::npos)
                                         ? pattern.substr(pos)
                                         : pattern.substr(pos, slash - pos);
        if (seg.empty() || seg == "." || seg == "..") {
            error = "invalid path segment in include pattern: " + std::string(pattern);
            return false;
        }
        if (slash == std::string_view::npos) break;
        pos = slash + 1;
    }

    const std::size_t last_slash = pattern.rfind('/');
    if (last_slash == std::string_view::npos) {
        dir_rel.clear();
        base.assign(pattern);
    } else {
        dir_rel.assign(pattern.substr(0, last_slash));
        base.assign(pattern.substr(last_slash + 1));
    }
    if (dir_rel.find('*') != std::string::npos || dir_rel.find('?') != std::string::npos) {
        error = "wildcards are only allowed in the filename: " + std::string(pattern);
        return false;
    }
    return true;
}

inline std::size_t first_diff_line(std::string_view a, std::string_view b)
{
    std::size_t line = 1;
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) return line;
        if (a[i] == '\n') ++line;
    }
    return line;
}

} // namespace boost_m::manifest_check::detail

export namespace boost_m::manifest_check {

inline RenderResult render_manifest(const std::filesystem::path& root)
{
    namespace fs = std::filesystem;
    RenderResult res;
    res.watched_files.emplace_back(kTemplateRel);

    std::string raw_template;
    const fs::path template_path = root / fs::path(kTemplateRel);
    if (!detail::read_binary_file(template_path, raw_template)) {
        res.error = "cannot read manifest template: " + std::string(kTemplateRel);
        return res;
    }

    const std::string norm_template = detail::normalize_lf(raw_template);
    std::string out;
    out.reserve(norm_template.size() + kGeneratedBanner.size() + 4096);
    out.append(kGeneratedBanner);

    for (std::string_view line : detail::split_lines_lf(norm_template)) {
        if (!line.starts_with(kIncludePrefix)) {
            out.append(line);
            out.push_back('\n');
            continue;
        }

        std::string pattern;
        if (!detail::parse_include_directive(line, pattern, res.error)) {
            return res;
        }
        std::string dir_rel;
        std::string base;
        if (!detail::validate_include_pattern(pattern, dir_rel, base, res.error)) {
            return res;
        }

        const bool has_wildcard =
            base.find('*') != std::string::npos || base.find('?') != std::string::npos;
        std::vector<std::string> matched;
        if (!has_wildcard) {
            std::error_code ec;
            if (!fs::is_regular_file(root / fs::path(pattern), ec)) {
                res.error = "included file not found: " + pattern;
                return res;
            }
            matched.push_back(pattern);
        } else {
            const fs::path target_dir = dir_rel.empty() ? root : (root / fs::path(dir_rel));
            res.watched_globs.push_back(detail::to_watch_glob(pattern));
            std::error_code ec;
            if (!fs::is_directory(target_dir, ec)) {
                res.error = "include directory not found: " +
                            (dir_rel.empty() ? std::string(".") : dir_rel);
                return res;
            }
            for (const auto& entry : fs::directory_iterator(target_dir, ec)) {
                if (ec) {
                    res.error = "failed to iterate include directory: " + dir_rel;
                    return res;
                }
                std::error_code file_ec;
                if (!entry.is_regular_file(file_ec)) continue;
                std::string fname;
                if (!detail::path_filename_to_ascii(entry.path().filename(), fname)) {
                    res.error = "non-ASCII filename is not supported in include directory: " +
                                (dir_rel.empty() ? std::string(".") : dir_rel);
                    return res;
                }
                if (detail::wildcard_match(base, fname)) {
                    matched.push_back(dir_rel.empty() ? fname : (dir_rel + "/" + fname));
                }
            }
            if (matched.empty()) {
                res.error = "include pattern matched no files: " + pattern;
                return res;
            }
            std::sort(matched.begin(), matched.end());
        }

        for (std::size_t idx = 0; idx < matched.size(); ++idx) {
            const std::string& rel = matched[idx];
            res.watched_files.push_back(rel);

            std::string raw_inc;
            if (!detail::read_binary_file(root / fs::path(rel), raw_inc)) {
                res.error = "cannot read included file: " + rel;
                return res;
            }
            const std::string norm_inc = detail::normalize_lf(raw_inc);
            for (std::string_view inc_line : detail::split_lines_lf(norm_inc)) {
                if (inc_line.starts_with(kIncludePrefix)) {
                    res.error = "nested ##@include is not supported (found in " + rel + ")";
                    return res;
                }
            }

            std::string_view body(norm_inc);
            while (!body.empty() && body.back() == '\n') {
                body.remove_suffix(1);
            }

            if (idx > 0) {
                out.push_back('\n');
            }
            out.append("# --- from ");
            out.append(rel);
            out.append(" ---\n");
            if (!body.empty()) {
                out.append(body);
                out.push_back('\n');
            }
        }
    }

    res.ok = true;
    res.content = std::move(out);
    return res;
}

inline DriftResult check_manifest_drift(const std::filesystem::path& root)
{
    namespace fs = std::filesystem;
    DriftResult res;
    res.watched_files.emplace_back(kManifestRel);

    RenderResult rendered = render_manifest(root);
    res.watched_files.insert(res.watched_files.end(),
                             rendered.watched_files.begin(),
                             rendered.watched_files.end());
    res.watched_globs = std::move(rendered.watched_globs);

    if (!rendered.ok) {
        res.error = std::move(rendered.error);
        return res;
    }

    std::string actual;
    if (!detail::read_binary_file(root / fs::path(kManifestRel), actual)) {
        res.error = "cannot read " + std::string(kManifestRel);
        return res;
    }

    if (actual != rendered.content) {
        const std::size_t line = detail::first_diff_line(actual, rendered.content);
        const bool has_crlf = actual.find("\r\n") != std::string::npos;
        res.error =
            "mcpp.toml has drifted from mcpp/mcpp.toml.in and its included fragments "
            "(first difference at line " +
            std::to_string(line) + (has_crlf ? ", CRLF detected" : "") +
            "); run `python3 tools/gen_features.py` to regenerate.";
        return res;
    }

    res.ok = true;
    return res;
}

} // namespace boost_m::manifest_check
