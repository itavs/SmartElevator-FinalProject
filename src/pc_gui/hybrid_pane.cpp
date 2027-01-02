#include "hybrid_pane.hpp"
#include "../synthetic_execution.hpp"
#include <cmath>
#include "simulation_worker.hpp"
#include "smartelevator/hybrid_run.hpp"
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QThread>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <chrono>
#include <condition_variable>

namespace smartelevator {
using namespace physical;
namespace {
using Clock = std::chrono::steady_clock;
QString str(const std::string& s) { return QString::fromStdString(s); }
QString sec(double t) { return QString::number(t,'f',3)+" s"; }
QString ms(Millis t) { return QString::number(t)+" ms"; }
QString number(double n) { return QString::number(n,'g',7); }
QString motion(Motion m) { return m==Motion::rest ? "Rest" : m==Motion::up ? "Up" : "Down"; }
QString door(Door d) { return d==Door::closed ? "Closed" : d==Door::open ? "Open" : "In transit"; }
QString yes(bool v) { return v ? "Yes" : "No"; }
QString quality(Quality q) {
    static const char* names[]{"Valid","Missing","Invalid","Stale","Contradictory","Not applicable"};
    return names[static_cast<unsigned>(q)];
}
QString fault(Reason r) {
    static const char* names[]{"None","Configuration","Unexpected","Unauthorized","Expired","Conflict",
        "Order","Exhausted","Clock","Position","Motion","Load","Door","Limit","Emergency","Protection",
        "Hold","Link timeout","Encoder","Disagreement","Restart","Interruption"};
    return names[static_cast<unsigned>(r)];
}
QString stage(AttemptStage s) {
    static const char* names[]{"Waiting for retry","Released / waiting","Assigned / waiting","Boarding",
        "Boarded","Destination reached","Exited","Pickup failed"};
    return names[static_cast<unsigned>(s)];
}
QLabel* label(QString text, const char* name = "subtle") {
    auto* l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(name);
    return l;
}
QTreeWidget* table(const char* name, const QStringList& columns) {
    auto* t = new QTreeWidget;
    t->setObjectName(name);
    t->setColumnCount(static_cast<int>(columns.size()));
    t->setHeaderLabels(columns);
    t->setRootIsDecorated(false);
    t->setAlternatingRowColors(true);
    t->setUniformRowHeights(true);
    t->header()->setStretchLastSection(false);
    t->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->header()->setMinimumSectionSize(90);
    return t;
}
void row(QTreeWidget* t, int index, const QStringList& fields) {
    auto* item = t->topLevelItem(index);
    if (!item) item = new QTreeWidgetItem(t);
    for (int i=0; i<fields.size(); ++i) {
        if (item->text(i) != fields[i]) item->setText(i,fields[i]);
    }
}
void renderSession(QTreeWidget* table, const hybrid::View& view) {
    const auto& session = *view.session;
    const auto& fleet = view.fleet;
    const auto now = static_cast<Millis>(std::llround(fleet.virtual_time_s * 1000));
    static const char* states[]{"Fresh","Negotiating","Ready","Active","Cancelling","Recovering","Inhibited","Failed"};
    static const char* stages[]{"Unknown","Submitted","Received","Accepted","Rejected","Completed","Cancelled"};
    int i=0;
    auto put = [&](QString name, QString value, QString detail) {
        row(table,i++,{name,value,detail});
    };
    put("Session",states[unsigned(session.state)],"Motion DENIED");
    put("Duplicates",QString::number(session.duplicates),"Suppressed");
    if (session.state == execution::State::failed || view.fault != Reason::none)
        put("Fault / stop",fault(view.fault),sec(fleet.virtual_time_s)+" "+str(fleet.reason));
    if (view.heads.size() == fleet.elevators.size()) {
        for (std::size_t j=0; j<fleet.elevators.size(); ++j)
            if (fleet.elevators[j].id == view.mock_id && !view.heads[j].empty())
                put("Outstanding",str(view.heads[j]),"Not complete");
    }
    for (auto it=session.history.rbegin(); it!=session.history.rend(); ++it) {
        const auto& op=*it;
        const auto& c=op.command;
        put(QString("Op %1 / visit %2").arg(c.operation).arg(c.visit),
            QString("%1 floor %2").arg(c.destination?"Exit":"Pickup").arg(c.floor),
            "Commanded "+ms(op.submitted));
        const bool accepted = op.stage==execution::Stage::completed || op.stage==execution::Stage::accepted;
        put("ACK",accepted ? "Accepted" : op.stage==execution::Stage::submitted ? "Unknown" : stages[unsigned(op.stage)],
            QString("Operation: %1").arg(stages[unsigned(op.stage)]));
        auto sample = [&](QString name, const std::optional<execution::Sample>& s) {
            if (!s) { put(name,"Unknown","No evidence"); return; }
            const auto age=now-s->occurred;
            put(name,QString("%1 / %2").arg(s->occurred).arg(s->received),
                QString("%1, age %2").arg(age<=session.freshness ? "Fresh" : "Stale").arg(ms(age)));
        };
        put("Evidence","Observed / received","As of snapshot");
        sample("Arrival",op.arrival);
        sample("Opening",op.opening);
        sample(!op.transfer ? "Transfer" : op.transfer->value==1 ? "Boarded" :
               op.transfer->value==2 ? "Exited" : "Pickup failed",op.transfer);
        sample("Closure",op.closure);
        put("Confirmed",op.stage==execution::Stage::completed ? "Visit complete" : "Incomplete",
            "Synthetic only");
    }
    while (table->topLevelItemCount()>i) delete table->takeTopLevelItem(i);
}
} // namespace

// A single, joined producer owns this run. Only the newest immutable view crosses threads.
class HybridJob final : public QThread, public hybrid::Observer {
public:
    std::array<QString,3> paths;
    AllocationPolicy policy{};
    hybrid::Script script{};
    std::optional<hybrid::detail::Delivery> delivery;
    double speed = 1;
    QString error;
    std::fenv_t environment{};
    void cancel() {
        std::lock_guard lock(mutex_);
        stop_ = true;
        wake_.notify_one();
    }
    std::shared_ptr<const hybrid::View> take() {
        std::lock_guard lock(mutex_);
        return std::move(slot_);
    }
private:
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stop_ = false;
    Clock::time_point origin_, refresh_;
    std::shared_ptr<const hybrid::View> slot_;
    bool wantsFrame(double) override { return Clock::now() >= refresh_; }
    void publish(hybrid::View view) override {
        auto next = std::make_shared<const hybrid::View>(std::move(view));
        std::lock_guard lock(mutex_);
        slot_ = std::move(next);
        refresh_ = Clock::now() + std::chrono::milliseconds(25);
    }
    bool proceed(double next) override {
        std::unique_lock lock(mutex_);
        if (speed > 0)
            wake_.wait_until(lock,origin_ + std::chrono::duration<double>(next/speed),[this]{return stop_;});
        return !stop_;
    }
    void run() override try {
        if (std::fesetenv(&environment)) { error="Floating point environment unavailable"; return; }
        auto input = prepareGuiImport(paths[0],paths[2],0);
        if (auto* e = std::get_if<Error>(&input)) { error=str(e->message); return; }
        const auto& data = *std::get<GuiImport>(input);
        QFile file(paths[1]);
        if (!file.open(QIODevice::ReadOnly)) { error="Cannot read the synthetic profile"; return; }
        const auto bytes = file.read(65537);
        if (file.error()!=QFileDevice::NoError || !file.atEnd()) { error="Unreadable or oversized profile"; return; }
        const auto profile = mock::parseMock(bytes.toStdString());
        if (data.originals.empty()) { error="Select a CSV with at least one passenger"; return; }
        origin_ = refresh_ = Clock::now();
        if (delivery) {
            auto cfg = data.config;
            hybrid::detail::validateHybrid(cfg);
            hybrid::Report report;
            hybrid::detail::SyntheticExecution provider(cfg,profile,script,report,*delivery);
            hybrid::detail::execute(cfg,data.originals,policy,70,this,provider,report);
            return;
        }
        auto result = hybrid::run(data.config,profile,data.originals,policy,script,70,this);
        if (auto* e = std::get_if<Error>(&result)) error=str(e->message);
    } catch (const Error& e) { error=str(e.message); }
      catch (const std::exception& e) { error=QString::fromUtf8(e.what()); }
};

HybridPane::HybridPane(QWidget* parent) : QWidget(parent) {
    setStyleSheet(R"(
        QTabWidget::pane { border: 1px solid #33434d; background:#111c26; }
        QTabBar::tab { padding: 7px 15px; background:#192934; color:#b0c2cb; }
        QTabBar::tab:selected { color:#8be4ca; background:#203b40; }
        QTreeWidget::item { padding: 3px 4px; }
        QPushButton#hybridStart:enabled { background:#61d9b6; color:#10251f; font-weight:700; }
        QLabel#hybridStatus { color:#8be4ca; font-weight:600; }
        QLabel#hybridStatus[alert="true"] { color:#ffb383; }
    )");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    auto* toolbar = new QWidget;
    toolbar->setObjectName("toolbar");
    auto* top = new QVBoxLayout(toolbar);
    auto* line = new QHBoxLayout;
    top->addLayout(line);
    auto combo = [&](const char* name, const QStringList& items) {
        auto* box = new QComboBox;
        box->setObjectName(name);
        box->addItems(items);
        line->addWidget(box);
        return box;
    };
    auto button = [&](const char* name, const char* text) {
        auto* b = new QPushButton(text);
        b->setObjectName(name);
        line->addWidget(b);
        return b;
    };
    policy_=combo("hybridPolicy",{"Queue-aware ETD","Nearest source"});
    settings_=button("hybridSettings","Scenario files");
    settings_->setCheckable(true);
    line->addWidget(label("Mock script"));
    script_=combo("hybridScript",{"Normal","Emergency","Link loss","Missing position","Stale position",
                                  "Contradictory position","Duplicate confirmation","Missing exit","Invalid position"});
    using D = hybrid::detail::Delivery;
    script_->addItem("Session: normal",int(D::normal));
    script_->addItem("Session: delay exit",int(D::delayed_exit));
    script_->addItem("Session: duplicate",int(D::duplicate));
    script_->addItem("Session: link loss",int(D::disconnect_exit));
    script_->addItem("Session: restart",int(D::restart_close));
    line->addStretch();
    pace_=combo("hybridPace",{"1x","4x","20x","Unpaced"});
    pace_->setCurrentIndex(1);
    start_=button("hybridStart","Start run");
    stop_=button("hybridStop","Stop");
    reset_=button("hybridReset","Reset");
    files_=new QWidget;
    auto* grid = new QGridLayout(files_);
    grid->setContentsMargins(0,0,0,0);
    const QStringList names{"Building JSON","Synthetic profile","Requests CSV"};
    const QStringList defaults{"examples/hybrid-config.json","config/physical_elevator.mock.json",
                               "examples/hybrid-requests.csv"};
    for (int i=0; i<3; ++i) {
        auto* path = new QLineEdit(QDir(QCoreApplication::applicationDirPath()).filePath(defaults[i]));
        path->setObjectName("hybridFile"+QString::number(i));
        paths_[i]=path;
        grid->addWidget(label(names[i]),i,0);
        grid->addWidget(path,i,1);
        auto* browse = new QPushButton("Browse");
        grid->addWidget(browse,i,2);
        connect(browse,&QPushButton::clicked,this,[this,path,i]{
            const auto name=QFileDialog::getOpenFileName(this,"Select scenario input",path->text(),
                                                         i==2?"CSV (*.csv)":"JSON (*.json)");
            if (!name.isEmpty()) path->setText(name);
        });
    }
    grid->addWidget(label("Synthetic only   /   Local allocation   /   70 kg per passenger   /   No board connection"),3,1);
    files_->hide();
    connect(settings_,&QPushButton::toggled,files_,&QWidget::setVisible);
    top->addWidget(files_);
    status_=label("","hybridStatus");
    status_->setWordWrap(true);
    top->addWidget(status_);
    layout->addWidget(toolbar);

    auto* metrics = new QHBoxLayout;
    const QStringList titles{"Run time","Released","At destination","Exited","Unfinished¹","Unreleased","Objective"};
    for (int i=0; i<titles.size(); ++i) {
        auto* card = new QFrame;
        card->setObjectName("metric");
        auto* stack = new QVBoxLayout(card);
        stack->setSpacing(1);
        stack->addWidget(label(titles[i],"metricTitle"));
        values_[i]=label("—","metricValue");
        values_[i]->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        stack->addWidget(values_[i]);
        metrics->addWidget(card,1);
    }
    layout->addLayout(metrics);
    auto* main = new QSplitter(Qt::Horizontal);
    main->setChildrenCollapsible(false);
    auto* panel = new QFrame;
    panel->setObjectName("pane");
    auto* stack = new QVBoxLayout(panel);
    heading_=label("Building","policyTitle");
    stack->addWidget(heading_);
    building_=new BuildingView;
    building_->setObjectName("hybridBuilding");
    stack->addWidget(building_,1);
    decision_=label("","decision");
    decision_->setWordWrap(true);
    stack->addWidget(decision_);
    main->addWidget(panel);
    auto* tabs = new QTabWidget;
    tabs->setObjectName("hybridDetails");
    sensors_=table("hybridSensors",{"Synthetic monitor","Value","Evidence"});
    sensors_->header()->setSectionResizeMode(1,QHeaderView::Stretch);
    tabs->addTab(sensors_,"Controller");
    visits_=table("hybridVisits",{"Car","Head visit","Queue","Assigned","Reached","Door"});
    tabs->addTab(visits_,"Visits");
    riders_=table("hybridRiders",{"Original","Attempt","Route","Car","Lifecycle"});
    riders_->header()->setStretchLastSection(true);
    tabs->addTab(riders_,"Passengers");
    session_=table("hybridSession",{"Synthetic v2","State / value","Evidence (ms)"});
    tabs->addTab(session_,"Session");
    main->addWidget(tabs);
    main->setSizes({730,470});
    layout->addWidget(main,1);
    reason_=label("");
    reason_->setWordWrap(true);
    layout->addWidget(reason_);
    connect(start_,&QPushButton::clicked,this,&HybridPane::start);
    connect(stop_,&QPushButton::clicked,this,[this]{if(job_) { job_->cancel(); stop_->setEnabled(false); }});
    connect(reset_,&QPushButton::clicked,this,[this]{
        const auto previous = latest_;
        shutdown();
        // A terminal outcome may have overtaken the last poll. Show it before allowing dismissal.
        if (latest_ != previous && latest_ && latest_->fleet.terminal &&
            latest_->fault != Reason::interruption) {
            reason_->setText(reason_->text()+"   ·   Reset again to clear this result.");
            return;
        }
        clear();
    });
    for (auto* input : paths_)
        connect(input,&QLineEdit::textChanged,this,[this]{if (!running()) clear();});
    for (auto* selector : {policy_,script_,pace_})
        connect(selector,&QComboBox::currentIndexChanged,this,[this]{if (!running()) clear();});
    auto* timer = new QTimer(this);
    connect(timer,&QTimer::timeout,this,&HybridPane::poll);
    timer->start(25);
    clear();
}

HybridPane::~HybridPane() { shutdown(); }

void HybridPane::status(QString text, bool alert) {
    status_->setText(text);
    if (status_->property("alert").toBool() == alert) return;
    status_->setProperty("alert",alert);
    status_->style()->unpolish(status_);
    status_->style()->polish(status_);
}

void HybridPane::controls(bool busy) {
    for (auto* w : {policy_,script_,pace_}) w->setEnabled(!busy);
    files_->setEnabled(!busy);
    start_->setEnabled(!busy);
    stop_->setEnabled(busy);
    emit runningChanged(busy);
}

void HybridPane::clear() {
    latest_.reset();
    building_->clear();
    for (auto* tableView : {sensors_,riders_,visits_,session_}) tableView->clear();
    row(session_,0,{"Session","Inactive","Select a Session script"});
    for (auto* value : values_) value->setText("—");
    heading_->setText("Hybrid fleet   /   Two virtual cars + one mock");
    decision_->setText("Waiting for an allocation");
    status("Ready   ·   Synthetic controller and sensors   ·   Local allocation only   ·   No physical execution");
    reason_->setText("¹ Released passengers still awaiting their destination. Playback applies to the entire synthetic run.");
    controls(false);
}

void HybridPane::start() {
    if (job_) return;
    clear();
    job_ = new HybridJob;
    job_->setParent(this);
    job_->setObjectName("hybridWorker");
    if (std::fegetenv(&job_->environment)) {
        delete job_;
        job_=nullptr;
        status("Cannot copy floating point environment",true);
        return;
    }
    for (std::size_t i=0; i<paths_.size(); ++i) job_->paths[i]=paths_[i]->text();
    job_->policy = policy_->currentIndex()==0 ? AllocationPolicy::estimated_destination : AllocationPolicy::nearest_source;
    using S = hybrid::Script;
    constexpr S scripts[]{S::normal,S::emergency,S::link_loss,S::missing,S::stale,S::contradictory,S::duplicate,S::missing_exit,S::invalid_position};
    constexpr double speeds[]{1,4,20,0};
    if (script_->currentData().isValid()) {
        job_->delivery = static_cast<hybrid::detail::Delivery>(script_->currentData().toInt());
        findChild<QTabWidget*>("hybridDetails")->setCurrentWidget(session_);
    } else job_->script = scripts[script_->currentIndex()];
    job_->speed = speeds[pace_->currentIndex()];
    controls(true);
    status("Validating building, synthetic profile and requests…");
    settings_->setChecked(false);
    job_->start();
}

void HybridPane::shutdown() {
    if (!job_) return;
    job_->cancel();
    job_->wait();
    if (auto final = job_->take(); final && final->fleet.terminal) {
        latest_ = std::move(final);
        render();
    }
    delete job_;
    job_=nullptr;
    controls(false);
}

void HybridPane::poll() {
    if (!job_) return;
    const bool finished=job_->isFinished();
    if (finished) job_->wait();
    if (auto view = job_->take()) {
        latest_=std::move(view);
        render();
    }
    if (!finished) return;
    if (!job_->error.isEmpty()) {
        status("Run unavailable   ·   "+job_->error,true);
        settings_->setChecked(true);
    }
    shutdown();
}

void HybridPane::render() {
    const auto& v = *latest_;
    const auto& g = v.fleet;
    if (v.session) renderSession(session_,v);
    const auto& s = v.current;
    const auto& e = g.evaluation;
    const bool failed = v.fault != Reason::none;
    const auto car = str(v.mock_id);
    const auto source = [&](const std::string& id){return id == v.mock_id ? "Mock" : "Virtual";};
    const QStringList metrics{sec(g.virtual_time_s),QString("%1 / %2").arg(g.released_originals).arg(e.originals),
        QString::number(e.completed),QString::number(v.exited),QString::number(g.released_originals-e.completed),
        QString::number(e.originals-g.released_originals), e.total_s ? sec(*e.total_s) : "—"};
    for (int i=0; i<metrics.size(); ++i) values_[i]->setText(metrics[i]);
    heading_->setText(str(g.building_name)+"   /   "+QString::number(g.attempts)+
                      (g.attempts==1 ? " attempt" : " attempts")+"   ·   "+
                      QString::number(v.faults)+(v.faults==1 ? " fault" : " faults"));
    QString message=str(g.status)+"   ·   "+car+"   /   Synthetic";
    if (failed) {
        message += "   ·   "+fault(v.fault)+" at "+sec(g.virtual_time_s)+"   ·   Stop and inhibit requested";
        if (v.rejected && v.rejected->position_mm.quality != Quality::valid)
            message += "   ·   "+quality(v.rejected->position_mm.quality)+" position";
        if (v.work) message += "   ·   Interrupted visit "+QString::number(v.work->visit)+" → "+QString::number(v.work->floor);
    }
    if (g.terminal) message += "   ·   "+str(g.reason);
    status(message,failed || (g.terminal && !e.total_s));
    const auto& previous=v.last_valid;
    QString footer="¹ Released, destination pending   ·   Synthetic data only";
    if (!s && previous)
        footer += "   ·   Last valid "+number(previous->position_mm.value)+" mm at "+ms(previous->acquired_ms)+
            "   ·   Age "+number(g.virtual_time_s*1000-static_cast<double>(previous->acquired_ms))+" ms   ·   Rest unconfirmed";
    reason_->setText(footer);
    QString direction = s ? motion(s->motion.value)+" · "+door(s->door.value) : "Fault";
    building_->presentHybrid({0,0,0,g.virtual_time_s,std::shared_ptr<const GuiSnapshot>(latest_,&g)},v.mock_id,direction,bool(s));
    if (g.last_assignment) {
        const auto& a=*g.last_assignment;
        decision_->setText(QString("Latest allocation    %1    ·    %2 → %3    /    %4    ·    %5")
            .arg(str(a.request_id)).arg(a.pickup).arg(a.destination).arg(str(a.elevator_id),source(a.elevator_id)));
    }

    int index=0;
    auto field = [&](QString name,QString value,QString origin){
        row(sensors_,index++,{name,value,origin});
    };
    static const char* states[]{"Inhibited","Ready","Starting","Moving","Stopping","Holding","Opening","Service","Closing","Fault"};
    static const char* actions[]{"None","Inhibit","Up","Down","Stop and hold","Open","Close","Stop and inhibit"};
    field("Controller",states[static_cast<unsigned>(v.state)],car);
    field("Last action",actions[static_cast<unsigned>(v.last_action)],"Request · "+ms(v.action_ms));
    field("Rest + hold",s ? yes(v.secured) : "Unknown",v.secured ? "Confirmed" : "Unconfirmed");
    field("Operation / visit",v.work ? QString("%1 / %2").arg(v.work->operation).arg(v.work->visit) : "—",
          v.work ? (failed ? "Interrupted" : "Active") : "None");
    field("Target",v.work ? QString::number(v.work->floor) : "—","Authorized");
    field("Fault",fault(v.fault),failed ? sec(g.virtual_time_s) : "Controller");
    const auto& raw = s ? s : v.rejected;
    const auto unavailable = failed ? "Unavailable" : "Unknown";
    auto reading = [&](QString name, auto member, auto format){
        if (!raw) { field(name,unavailable,"No frame"); return; }
        const auto& item=(*raw).*member;
        const auto q=quality(item.quality);
        if (item.quality!=Quality::valid) field(name,q,s ? "Observation" : "Rejected");
        else if (!s) field(name,"Unavailable","Rejected frame");
        else field(name,format(item.value),"Valid");
    };
    reading("Motion",&Observation::motion,motion);
    reading("Position",&Observation::position_mm,[](double n){return number(n)+" mm";});
    reading("Load",&Observation::load_g,[](double n){return number(n)+" g";});
    reading("Door contact",&Observation::door,door);
    reading("Upper limit",&Observation::upper,yes);
    reading("Lower limit",&Observation::lower,yes);
    reading("Emergency",&Observation::emergency,yes);
    if (v.fault==Reason::emergency) row(sensors_,index-1,{"Emergency","Triggered","Fault"});
    reading("Drive protection",&Observation::protected_drive,yes);
    reading("Encoder consistent",&Observation::encoder_consistent,yes);
    field("Link",v.fault==Reason::link ? "Timeout" : s ? yes(s->link.value) : "Unknown","Synthetic");
    field("Heartbeat",s ? ms(s->heartbeat_ms) : "Unavailable","Last progress");
    field("Acquisition",s ? ms(s->acquired_ms) : "Unavailable","Mock clock");
    field("Age",s ? number(std::max(0.,g.virtual_time_s*1000-static_cast<double>(s->acquired_ms)))+" ms" : "Unknown","Run clock");

    for (std::size_t i=0; i<g.elevators.size(); ++i) {
        const auto& lift=g.elevators[i];
        const bool mockCar=lift.id==v.mock_id;
        int assigned=0, reached=0;
        for (const auto& rider : v.riders) {
            if (rider.attempt.elevator != lift.id) continue;
            ++assigned;
            if (rider.attempt.stage==AttemptStage::completed || rider.attempt.stage==AttemptStage::exited) ++reached;
        }
        QStringList stops;
        for (auto floor : lift.stop_preview) stops<<QString::number(floor);
        const auto phase=lift.physical.phase;
        QString contact=phase==PhysicalPhase::opening || phase==PhysicalPhase::closing ? phaseName(phase) :
            phase==PhysicalPhase::entering || phase==PhysicalPhase::exiting || phase==PhysicalPhase::service_begin ? "Open" : "Closed";
        if (mockCar) {
            contact=s ? door(s->door.value) : "Unknown";
            field("Logical load",s ? number(lift.physical.load_kg)+" kg" : "Unknown","Mapped");
            field("Outstanding",QString::number(lift.remaining_stops)+(lift.remaining_stops==1 ? " visit" : " visits"),"PC plan");
        }
        row(visits_,static_cast<int>(i),{str(lift.id)+" · "+source(lift.id),str(v.heads[i]),
            stops.isEmpty() ? "—" : stops.join(" → "),QString::number(assigned),QString::number(reached),contact});
    }
    for (std::size_t i=0; i<v.riders.size(); ++i) {
        const auto& rider=v.riders[i];
        const auto& a=rider.attempt;
        row(riders_,static_cast<int>(i),{str(rider.original),str(a.request.request_id),
            QString("%1 → %2").arg(a.request.src).arg(a.request.dst),
            a.elevator ? str(*a.elevator)+" · "+source(*a.elevator) : "—",
            rider.infeasible ? "Infeasible" : stage(a.stage)});
    }
}
} // namespace smartelevator
