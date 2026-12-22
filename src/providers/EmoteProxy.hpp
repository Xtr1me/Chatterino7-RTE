// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "common/network/RetryingGet.hpp"
#include "singletons/Settings.hpp"

#include <QUrl>

#include <functional>
#include <initializer_list>
#include <utility>

namespace chatterino::emoteproxy {

enum class Service {
    SevenTV,
    BTTV,
    FFZ,
};

inline constexpr auto BASE_URL = "https://ext.rte.net.ru:8443";

inline bool matchesHost(const QString &host, Service service)
{
    switch (service)
    {
        case Service::SevenTV:
            return host == u"7tv.io" || host == u"cdn.7tv.app";
        case Service::BTTV:
            return host == u"api.betterttv.net" ||
                   host == u"cdn.betterttv.net";
        case Service::FFZ:
            return host == u"api.frankerfacez.com" ||
                   host == u"api2.frankerfacez.com" ||
                   host == u"cdn.frankerfacez.com" ||
                   host == u"cdn2.frankerfacez.com";
    }
    return false;
}

inline bool enabled(Service service)
{
    const auto *settings = getSettings();
    switch (service)
    {
        case Service::SevenTV:
            return settings->rteProxySevenTV;
        case Service::BTTV:
            return settings->rteProxyBTTV;
        case Service::FFZ:
            return settings->rteProxyFFZ;
    }
    return false;
}

inline QString proxiedUrl(const QString &url, Service service)
{
    if (!enabled(service))
    {
        return url;
    }

    const QUrl target(url);
    if (!target.isValid() || !target.userInfo().isEmpty() ||
        target.hasQuery() || target.hasFragment() || target.port(443) != 443 ||
        target.scheme() != u"https" ||
        !matchesHost(target.host().toLower(), service))
    {
        return url;
    }

    return QString::fromLatin1(BASE_URL) + u'/' + url;
}

/// Return the original HTTPS emote URL only for requests made through our
/// fixed proxy endpoint and for one of the explicitly supported providers.
inline QString directFallbackUrl(const QString &url)
{
    if (!getSettings()->rteProxyFallback)
    {
        return {};
    }

    const QString prefix = QString::fromLatin1(BASE_URL) + u"/https://";
    if (!url.startsWith(prefix))
    {
        return {};
    }

    const QString directUrl =
        url.mid(QString::fromLatin1(BASE_URL).size() + 1);
    const QUrl target(directUrl);
    if (!target.isValid() || !target.userInfo().isEmpty() ||
        target.hasQuery() || target.hasFragment() || target.port(443) != 443 ||
        target.scheme() != u"https")
    {
        return {};
    }
    for (const auto service : {Service::SevenTV, Service::BTTV, Service::FFZ})
    {
        if (matchesHost(target.host().toLower(), service))
        {
            return directUrl;
        }
    }
    return {};
}

/// Issue a public emote GET, retrying it against the provider directly if the
/// proxy request fails and the fallback setting is enabled.
inline void get(const QString &url, Service service,
                std::function<void(NetworkResult)> onSuccess,
                std::function<void(NetworkResult)> onError, int timeout = 0,
                bool retry429 = false)
{
    const auto proxied = proxiedUrl(url, service);
    const bool useProxy = proxied != url;
    const bool useFallback = useProxy && getSettings()->rteProxyFallback;

    const auto start = [timeout](const QString &requestUrl,
                                 std::function<void(NetworkResult)> success,
                                 std::function<void(NetworkResult)> error,
                                 bool retryRateLimit) {
        if (retryRateLimit)
        {
            network::fetchWithBackoff(QUrl(requestUrl), std::move(success),
                                      std::move(error), timeout);
            return;
        }

        auto request = NetworkRequest(QUrl(requestUrl))
                           .onSuccess(std::move(success))
                           .onError(std::move(error));
        if (timeout > 0)
        {
            request = std::move(request).timeout(timeout);
        }
        request.execute();
    };

    if (!useFallback)
    {
        start(useProxy ? proxied : url, std::move(onSuccess),
              std::move(onError), retry429);
        return;
    }

    auto fallbackSuccess = onSuccess;
    start(proxied, std::move(onSuccess),
          [start, url, retry429, onSuccess = std::move(fallbackSuccess),
           onError = std::move(onError)](NetworkResult) mutable {
              start(url, std::move(onSuccess), std::move(onError), retry429);
          },
          false);
}

}  // namespace chatterino::emoteproxy
