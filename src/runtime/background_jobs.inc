struct BackgroundJobs::Impl {
    struct Entry {
        std::function<BackgroundJobSnapshot()> snapshot;
        std::weak_ptr<tasks::Task> task;
    };
    mutable std::mutex lock;
    std::map<std::uint64_t,Entry> records;
};

namespace detail {
struct BackgroundJobAccess {
    static bool insert(BackgroundJobs& registry,const std::shared_ptr<tasks::Task>& task,
                       std::function<BackgroundJobSnapshot()> snapshot) {
        auto& impl=*registry.impl_;
        std::lock_guard lock(impl.lock);
        constexpr std::size_t limit=128;
        while(impl.records.size()>=limit) {
            const auto prior=std::find_if(impl.records.begin(),impl.records.end(),[](const auto& item){
                const auto existing=item.second.task.lock();
                return !existing||existing->done();
            });
            if(prior==impl.records.end())return false;
            impl.records.erase(prior);
        }
        impl.records.emplace(task->id(),BackgroundJobs::Impl::Entry{std::move(snapshot),task});
        return true;
    }
};
}

BackgroundJobs::BackgroundJobs():impl_(std::make_unique<Impl>()){}
BackgroundJobs::~BackgroundJobs(){cancelAll();}

std::vector<BackgroundJobSnapshot> BackgroundJobs::snapshots() const {
    std::vector<std::function<BackgroundJobSnapshot()>> readers;
    {
        std::lock_guard lock(impl_->lock);
        readers.reserve(impl_->records.size());
        for(const auto& [id,entry]:impl_->records) {
            (void)id;
            readers.push_back(entry.snapshot);
        }
    }
    std::vector<BackgroundJobSnapshot> rows;
    rows.reserve(readers.size());
    for(const auto& read:readers)rows.push_back(read());
    return rows;
}
bool BackgroundJobs::cancel(std::uint64_t id) {
    std::lock_guard lock(impl_->lock);
    const auto found=impl_->records.find(id);
    if(found==impl_->records.end())return false;
    const auto task=found->second.task.lock();
    if(!task||task->done())return false;
    task->cancel();
    return true;
}
void BackgroundJobs::cancelAll() {
    std::lock_guard lock(impl_->lock);
    for(const auto& [id,entry]:impl_->records) {
        (void)id;
        if(const auto task=entry.task.lock();task&&!task->done())task->cancel();
    }
}