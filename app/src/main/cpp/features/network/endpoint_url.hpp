#pragma once
#include <algorithm>
#include <charconv>
#include <string>
#include <string_view>

namespace solis::endpoints {
  // Replace the origin of `url` with `newOrigin`.
  // An empty result tells the caller to reuse the original managed string/URL.
  inline std::string replaceOrigin(std::string_view url, const std::string& newOrigin) {
    // JNI modified UTF-8 encodes Java U+0000 as two nonzero bytes.
    if (url.find('\0') != std::string_view::npos || url.find("\xC0\x80") != std::string_view::npos) return {};
    if (newOrigin.empty()) return {};
    constexpr std::string_view scheme  = "https://";
    constexpr std::string_view hosts[] = {
      "d2ilil7yh5oi1v.cloudfront.net",
      "climaster.game-idolypride.jp",
      "api.game-idolypride.jp",
      "api.octo-cloud.com",
      "id.qseed.jp",
      "securetoken.googleapis.com",
      "www.googleapis.com",
      "firebaseinstallations.googleapis.com",
      "android.apis.google.com",
      "firebasestorage.googleapis.com",
      "firebase-settings.crashlytics.com",
    };
    auto asciiEqual = [](std::string_view input, std::string_view lower) {
      return input.size() == lower.size() && std::equal(input.begin(), input.end(), lower.begin(), [](char a, char b) {
               return (a >= 'A' && a <= 'Z' ? a + ('a' - 'A') : a) == b;
             });
    };
    if (!asciiEqual(url.substr(0, scheme.size()), scheme)) return {};
    const auto end       = url.find_first_of("/?#", scheme.size());
    const auto authority = url.substr(scheme.size(), end == std::string_view::npos ? std::string_view::npos : end - scheme.size());
    const auto colon     = authority.find(':');
    const auto host      = authority.substr(0, colon);
    if (!std::ranges::any_of(hosts, [&](auto allowed) { return asciiEqual(host, allowed); })) return {};
    if (colon != std::string_view::npos) {
      unsigned port            = 0;
      const auto digits        = authority.substr(colon + 1);
      const auto [next, error] = std::from_chars(digits.data(), digits.data() + digits.size(), port);
      if (error != std::errc{} || next != digits.data() + digits.size() || port == 0 || port > 65535) return {};
    }
    const auto offset = scheme.size() + authority.size();
    const auto suffix = url.substr(offset);
    std::string result(newOrigin);
    result.append(suffix);
    return result;
  }
}
