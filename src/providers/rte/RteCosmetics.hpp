#pragma once

#include "messages/Image.hpp"
#include "providers/seventv/paints/Paint.hpp"

#include <pajlada/signals/scoped-connection.hpp>
#include <QHash>
#include <QObject>
#include <QQueue>
#include <QSet>

#include <memory>
#include <vector>

namespace chatterino {

class RteCosmetics : public QObject
{
public:
    static void initialize();
    static RteCosmetics *instance();

    ImagePtr badge(const QString &userId, bool staff) const;
    std::shared_ptr<Paint> paint(const QString &userId);

private:
    explicit RteCosmetics(QObject *parent);
    void refresh();
    void loadBadges(bool staff);
    void loadPaints();
    void pumpPaintRequests();

    struct Assignment {
        QString paintId;
        qint64 expires;
    };

    QHash<QString, ImagePtr> badges_;
    QHash<QString, ImagePtr> staffBadges_;
    QHash<QString, std::shared_ptr<Paint>> paints_;
    QHash<QString, Assignment> assignments_;
    QQueue<QString> pending_;
    QSet<QString> pendingIds_;
    int activeRequests_ = 0;
    bool badgeRequests_[2]{};
    bool paintRequest_ = false;
    std::vector<std::unique_ptr<pajlada::Signals::ScopedConnection>> connections_;
};

}  // namespace chatterino
