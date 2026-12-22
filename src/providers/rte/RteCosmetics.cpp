#include "providers/rte/RteCosmetics.hpp"

#include "Application.hpp"
#include "common/network/NetworkRequest.hpp"
#include "common/network/NetworkResult.hpp"
#include "providers/seventv/SeventvPaints.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QPointer>
#include <QTimer>
#include <QUrl>

namespace chatterino {
namespace {
const QString BASE = QStringLiteral("https://ext.rte.net.ru:8443");
QPointer<RteCosmetics> cosmetics;

QString idString(const QJsonValue &value)
{
    return value.isString() ? value.toString()
                            : value.toVariant().toString();
}

bool validUserId(const QString &id)
{
    if (id.isEmpty() || id.size() > 24)
    {
        return false;
    }
    for (QChar c : id)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
    }
    return true;
}

QString paintImageUrl(const QString &url)
{
    if (url.isEmpty())
    {
        return {};
    }
    if (url.startsWith(BASE + '/'))
    {
        return url;
    }
    // RTE's FFZ add-on serves paint images through its image proxy.
    return BASE + '/' + (url.startsWith('/') ? url.mid(1) : url);
}
}  // namespace

void RteCosmetics::initialize()
{
    if (!cosmetics)
    {
        cosmetics = new RteCosmetics(QCoreApplication::instance());
    }
}

RteCosmetics *RteCosmetics::instance()
{
    return cosmetics.data();
}

RteCosmetics::RteCosmetics(QObject *parent)
    : QObject(parent)
{
    auto *timer = new QTimer(this);
    timer->setInterval(15 * 60 * 1000);
    QObject::connect(timer, &QTimer::timeout, this, [this] { refresh(); });
    timer->start();
    getSettings()->rteBadges.connect([this] {
        if (getSettings()->rteBadges)
        {
            loadBadges(false);
            loadBadges(true);
        }
    }, this->connections_, false);
    getSettings()->rtePaints.connect([this] {
        if (getSettings()->rtePaints)
        {
            loadPaints();
        }
    }, this->connections_, false);
    refresh();
}

void RteCosmetics::refresh()
{
    if (getSettings()->rteBadges)
    {
        loadBadges(false);
        loadBadges(true);
    }
    if (getSettings()->rtePaints)
    {
        loadPaints();
    }
}

void RteCosmetics::loadPaints()
{
    if (this->paintRequest_)
    {
        return;
    }
    this->paintRequest_ = true;
    NetworkRequest(QUrl(BASE + "/api/paints"))
        .caller(this)
        .timeout(10000)
        .onSuccess([this](NetworkResult result) {
            QHash<QString, std::shared_ptr<Paint>> paints;
            const auto definitions = result.parseJson()["paints"].toArray();
            for (const auto &definition : definitions)
            {
                auto json = definition.toObject();
                const QString id = idString(json["id"]);
                if (id.isEmpty())
                {
                    continue;
                }
                // Current RTE paints use the same gradient types as 7TV.
                // Accept the newer gradients representation as well.
                const auto gradients = json["gradients"].toArray();
                if (!gradients.isEmpty())
                {
                    const auto gradient = gradients.first().toObject();
                    for (auto it = gradient.constBegin();
                         it != gradient.constEnd(); ++it)
                    {
                        json[it.key()] = it.value();
                    }
                }
                json["id"] = id;
                if (json["function"].toString() == "URL")
                {
                    json["image_url"] =
                        paintImageUrl(json["image_url"].toString());
                }
                if (auto parsed = parseSevenTVPaint(json))
                {
                    paints.insert(id, *parsed);
                }
            }
            if (!paints.isEmpty())
            {
                this->paints_.swap(paints);
                getApp()->getWindows()->invalidateChannelViewBuffers();
            }
        })
        .finally([this] { this->paintRequest_ = false; })
        .execute();
}

void RteCosmetics::loadBadges(bool staff)
{
    if (this->badgeRequests_[staff])
    {
        return;
    }
    this->badgeRequests_[staff] = true;
    NetworkRequest(QUrl(BASE + (staff ? "/api/staff-users" : "/api/badge-users")))
        .caller(this)
        .timeout(10000)
        .onSuccess([this, staff](NetworkResult result) {
            QHash<QString, ImagePtr> badges;
            auto list = result.parseJsonArray();
            if (list.isEmpty())
            {
                list = result.parseJson()["users"].toArray();
            }
            for (const auto &entry : list)
            {
                const auto object = entry.toObject();
                const auto id = idString(object["userId"]);
                const QUrl url(object["badgeUrl"].toString());
                if (!validUserId(id) || url.scheme() != "https" ||
                    url.host() != "ext.rte.net.ru" || !url.userInfo().isEmpty() ||
                    (url.port(443) != 443 && url.port() != 8443))
                {
                    continue;
                }
                badges.insert(id, Image::fromAutoscaledUrl({url.toString()}, 18));
            }
            (staff ? this->staffBadges_ : this->badges_).swap(badges);
            getApp()->getWindows()->forceLayoutChannelViews();
        })
        .finally([this, staff] { this->badgeRequests_[staff] = false; })
        .execute();
}

ImagePtr RteCosmetics::badge(const QString &userId, bool staff) const
{
    return (staff ? this->staffBadges_ : this->badges_).value(userId);
}

std::shared_ptr<Paint> RteCosmetics::paint(const QString &userId)
{
    if (!validUserId(userId))
    {
        return nullptr;
    }

    const auto now = QDateTime::currentMSecsSinceEpoch();
    const auto assignment = this->assignments_.constFind(userId);
    if (assignment != this->assignments_.constEnd() &&
        assignment->expires > now)
    {
        return this->paints_.value(assignment->paintId);
    }

    if (!this->pendingIds_.contains(userId) && this->pending_.size() < 512)
    {
        this->pendingIds_.insert(userId);
        this->pending_.enqueue(userId);
        pumpPaintRequests();
    }

    return assignment == this->assignments_.constEnd()
               ? nullptr
               : this->paints_.value(assignment->paintId);
}

void RteCosmetics::pumpPaintRequests()
{
    if (!getSettings()->rtePaints)
    {
        this->pending_.clear();
        this->pendingIds_.clear();
        return;
    }
    while (this->activeRequests_ < 6 && !this->pending_.isEmpty())
    {
        auto userId = this->pending_.dequeue();
        ++this->activeRequests_;
        NetworkRequest(QUrl(BASE + "/api/paint/" + userId))
            .caller(this)
            .timeout(8000)
            .onSuccess([this, userId](NetworkResult result) {
                const auto json = result.parseJson();
                const auto id = json["has_paint"].toBool()
                                    ? idString(json["paint_id"])
                                    : QString{};
                if (this->assignments_.size() >= 10000)
                {
                    this->assignments_.erase(this->assignments_.begin());
                }
                const bool changed = this->assignments_.value(userId).paintId != id;
                this->assignments_.insert(
                    userId, {id, QDateTime::currentMSecsSinceEpoch() + 900000});
                if (changed)
                {
                    getApp()->getWindows()->invalidateChannelViewBuffers();
                }
            })
            .onError([this, userId](NetworkResult) {
                if (this->assignments_.size() >= 10000)
                {
                    this->assignments_.erase(this->assignments_.begin());
                }
                this->assignments_.insert(
                    userId, {{}, QDateTime::currentMSecsSinceEpoch() + 60000});
            })
            .finally([this, userId] {
                this->pendingIds_.remove(userId);
                --this->activeRequests_;
                pumpPaintRequests();
            })
            .execute();
    }
}

}  // namespace chatterino
