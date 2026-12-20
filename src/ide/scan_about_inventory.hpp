#pragma once

#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>

#include <utility>

namespace penta {

// The worker only reads data. The page receives the result on the GUI thread.
template<class Result, class Scan, class Apply>
void scanAboutInventory(QObject* page, Scan scan, Apply apply) {
    QPromise<Result> promise;
    promise.start();
    auto future = promise.future();
    auto* watcher = new QFutureWatcher<Result>(page);
    QObject::connect(page, &QObject::destroyed, watcher, [future]() mutable {
        future.cancel();
    });
    QObject::connect(watcher, &QFutureWatcher<Result>::finished, page,
                     [watcher, apply = std::move(apply)] {
        if (!watcher->isCanceled())
            apply(watcher->result());
        watcher->deleteLater();
    });
    watcher->setFuture(future);
    QThreadPool::globalInstance()->start([promise = std::move(promise), scan = std::move(scan)]() mutable {
        if (!promise.isCanceled()) {
            auto result = scan(promise);
            if (!promise.isCanceled())
                promise.addResult(std::move(result));
        }
        promise.finish();
    });
}

}
