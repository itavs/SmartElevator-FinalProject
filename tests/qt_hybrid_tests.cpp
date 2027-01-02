#include "main_window.hpp"
#include "hybrid_pane.hpp"
#include "smartelevator/hybrid_run.hpp"
#include <QtTest>
#include <QTabWidget>

using namespace smartelevator;
namespace {
template<class T> T* widget(QWidget& w, const char* id) {
    auto* value=w.findChild<T*>(id);
    if (!value) qFatal("Missing control %s",id);
    return value;
}
struct Window {
    MainWindow window;
    operator QWidget&() { return window; }
    HybridPane* pane=window.findChild<HybridPane*>();
    QComboBox* mode=widget<QComboBox>(*this,"executionMode");
    QComboBox* script=widget<QComboBox>(*this,"hybridScript");
    QComboBox* pace=widget<QComboBox>(*this,"hybridPace");
    QPushButton* start=widget<QPushButton>(*this,"hybridStart");
    QLabel* status=widget<QLabel>(*this,"hybridStatus");
    QTreeWidget* monitor=widget<QTreeWidget>(*this,"hybridSensors");
    QLineEdit* file(int i) {return widget<QLineEdit>(*this,qPrintable("hybridFile"+QString::number(i)));}
    Window() {
        window.resize(1360,850);
        window.show();
        mode->setCurrentIndex(1);
        pace->setCurrentIndex(3);
    }
    void capture(const QString& name) {
        const auto folder=qEnvironmentVariable("SMART_ELEVATOR_SCREENSHOT_DIR");
        if (folder.isEmpty()) return;
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(window.grab().save(QDir(folder).filePath(name+".png")));
    }
};
QByteArray readFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) qFatal("Missing fixture");
    return f.readAll();
}
void replaceFile(QLineEdit* edit,const QString& path,const QByteArray& data) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QCOMPARE(f.write(data),data.size());
    f.close();
    edit->setText(path);
}

struct Probe : hybrid::Observer {
    explicit Probe(int interval):every(interval){}
    int every, index=0;
    bool unloading=false, released=false, ordered=true;
    double prior=0;
    bool wantsFrame(double) override {return ++index % every == 0;}
    bool proceed(double t) override {return t>=prior;}
    void publish(hybrid::View v) override {
        const auto& g=v.fleet;
        ordered &= g.virtual_time_s >= prior;
        prior=g.virtual_time_s;
        if (g.virtual_time_s==10.67)
            unloading=g.elevators[0].physical.onboard==1 && g.evaluation.completed==2 && v.exited==1;
        if (g.virtual_time_s==10.87)
            released=g.elevators[0].physical.onboard==0 && v.exited==2;
    }
};
} // namespace

class HybridGuiTests final : public QObject {
    Q_OBJECT
private slots:
    void liveSessionCancellation() {
        Window w;
        w.script->setCurrentText("Session: normal");
        w.pace->setCurrentIndex(0);
        w.start->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.pane->latest() && w.pane->latest()->fleet.virtual_time_s >= 0.6,5000);
        const auto live=w.pane->latest();
        QVERIFY(live->session && live->session->state==execution::State::active);
        const auto& work=live->session->history.back();
        QVERIFY(work.stage==execution::Stage::accepted && !work.opening);
        auto* table=widget<QTreeWidget>(w,"hybridSession");
        QVERIFY(!table->findItems("Accepted",Qt::MatchExactly,1).isEmpty());
        widget<QPushButton>(w,"hybridStop")->click();
        QTRY_VERIFY(!w.pane->running());
        const auto final=w.pane->latest();
        QVERIFY(final && final->session && final->session->state==execution::State::inhibited);
        QVERIFY(final->session->history.back().stage==execution::Stage::cancelled);
        QVERIFY(!final->fleet.evaluation.total_s && !final->session->history.back().closure);
        QVERIFY(work.stage==execution::Stage::accepted);
        QCOMPARE(table->topLevelItem(0)->text(1),"Inhibited");
    }

    void sessionTelemetry() {
        Window w;
        auto* table=widget<QTreeWidget>(w,"hybridSession");
        auto cell=[&](int line,int column){ return table->topLevelItem(line)->text(column); };
        auto find=[&](const QString& text) {
            return !table->findItems(text,Qt::MatchExactly,0).isEmpty();
        };
        QCOMPARE(cell(0,1),"Inactive");
        for (const QString& script : QStringList{"Session: normal","Session: delay exit",
                 "Session: duplicate","Session: link loss","Session: restart","Normal"}) {
            w.script->setCurrentText(script);
            QCOMPARE(w.script->currentText(),script);
            w.start->click();
            QTRY_VERIFY_WITH_TIMEOUT(!w.pane->running(),10000);
            const auto v=w.pane->latest();
            QVERIFY(v && v->fleet.terminal);
            if (script=="Normal") {
                QVERIFY(!v->session);
                QCOMPARE(table->topLevelItemCount(),1);
                QCOMPARE(cell(0,1),"Inactive");
                continue;
            }
            QCOMPARE(widget<QTabWidget>(w,"hybridDetails")->currentWidget(),static_cast<QWidget*>(table));
            QVERIFY(v->session && find("ACK") && find("Boarded") && find("Closure"));
            const auto& history=v->session->history;
            const bool failure=script=="Session: link loss" || script=="Session: restart";
            QCOMPARE(history.size(),failure ? 2u : 4u);
            QVERIFY(history.front().closure);
            QVERIFY(!table->findItems("Stale",Qt::MatchContains,2).isEmpty());
            if (failure) {
                QCOMPARE(cell(0,1),"Failed");
                QVERIFY(find("Outstanding") && find("Fault / stop"));
                QVERIFY(!v->fleet.evaluation.total_s && !history.back().closure);
                QVERIFY(!table->findItems("Unknown",Qt::MatchExactly,1).isEmpty());
                QCOMPARE(history.back().transfer.has_value(),script=="Session: restart");
                QVERIFY(w.status->text().contains(script=="Session: restart" ?
                        "identity mismatch" : "disconnect"));
            } else {
                QCOMPARE(cell(0,1),"Ready");
                QVERIFY(!find("Fault / stop") && find("Exited"));
                QVERIFY(v->fleet.evaluation.total_s && qAbs(*v->fleet.evaluation.total_s-55.235)<1e-8);
                QVERIFY(history.back().transfer && history.back().closure);
                QCOMPARE(history.back().transfer->received>history.back().transfer->occurred,
                         script=="Session: delay exit");
                QCOMPARE(v->session->duplicates>0,script=="Session: duplicate");
            }
        }
    }

    void standaloneAndControls() {
        Window w;
        w.mode->setCurrentIndex(0);
        auto* policy=widget<QComboBox>(w,"allocationPolicy");
        QCOMPARE(policy->count(),5);
        QCOMPARE(policy->currentIndex(),2);
        QVERIFY(policy->isVisible());
        w.mode->setCurrentIndex(1);
        QVERIFY(!policy->isVisible());
        QVERIFY(w.start->isVisible());
        QVERIFY(!widget<QPushButton>(w,"pauseButton")->isVisible());
        QVERIFY(!widget<QPushButton>(w,"stepButton")->isVisible());
        widget<QPushButton>(w,"hybridSettings")->click();
        QVERIFY(w.file(1)->isVisible());
        w.window.resize(1024,720);
        QVERIFY(w.window.width()<=1024);
    }

    void policiesAndPacing() {
        Window w;
        for (int policy : {0,1}) {
            widget<QComboBox>(w,"hybridPolicy")->setCurrentIndex(policy);
            w.pace->setCurrentIndex(policy==0 ? 2 : 3);
            w.start->click();
            QTRY_VERIFY_WITH_TIMEOUT(!w.pane->running(),10000);
            QVERIFY2(w.pane->latest(),qPrintable(w.status->text()));
            const auto& v=*w.pane->latest();
            QCOMPARE(v.fleet.status,std::string("Completed"));
            QCOMPARE(v.fleet.elevators.size(),3u);
            QCOMPARE(v.fleet.evaluation.completed,5u);
            QCOMPARE(v.exited,5u);
            QVERIFY(v.fleet.evaluation.total_s);
            QCOMPARE(*v.fleet.evaluation.total_s,55.235);
            QCOMPARE(v.fleet.virtual_time_s,36.07);
            QCOMPARE(v.riders.size(),5u);
            auto* table=widget<QTreeWidget>(w,"hybridVisits");
            QCOMPARE(table->topLevelItemCount(),3);
            for (int i=0;i<3;++i) {
                QVERIFY(table->topLevelItem(i)->text(0).contains(i==0?"Mock":"Virtual"));
                QCOMPARE(table->topLevelItem(i)->text(4).toInt(),i==2 ? 1 : 2);
            }
            if (policy==0) {
                widget<QTabWidget>(w,"hybridDetails")->setCurrentIndex(2);
                w.capture("hybrid-complete");
            }
        }
    }

    void sharedTimelineAndExit() {
        Window w;
        const auto input=std::get<GuiImport>(prepareGuiImport(w.file(0)->text(),w.file(2)->text(),0));
        const auto m=physical::mock::parseMock(readFile(w.file(1)->text()).toStdString());
        for (auto policy : {AllocationPolicy::estimated_destination,AllocationPolicy::nearest_source}) {
            auto expected=std::get<hybrid::Report>(hybrid::run(input->config,m,input->originals,policy));
            for (int every : {1,37}) {
                Probe probe(every);
                auto actual=std::get<hybrid::Report>(hybrid::run(input->config,m,input->originals,policy,
                                                     hybrid::Script::normal,70,&probe));
                QCOMPARE(hybrid::describe(actual,input->config,m,policy,true),
                         hybrid::describe(expected,input->config,m,policy,true));
                QVERIFY(probe.ordered);
                if (every==1) QVERIFY(probe.unloading && probe.released);
            }
        }
    }

    void concurrentMotionAndCancellation() {
        Window w;
        w.pace->setCurrentIndex(0);
        w.start->click();
        QVERIFY(!w.mode->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(w.pane->latest() && w.pane->latest()->fleet.virtual_time_s >= 2.1,8000);
        const auto& v=*w.pane->latest();
        QVERIFY(v.current && !v.secured && v.current->motion.value==physical::Motion::up);
        QVERIFY(v.last_action==physical::Action::up);
        QVERIFY(v.fleet.elevators[1].motion && v.fleet.elevators[2].motion);
        QCOMPARE(v.fleet.released_originals,4u);
        QVERIFY(w.monitor->topLevelItem(1)->text(2).contains("Request"));
        QVERIFY(w.monitor->topLevelItem(6)->text(2).contains("Valid"));
        w.capture("hybrid-motion");
        widget<QPushButton>(w,"hybridStop")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.pane->running(),2000);
        QVERIFY(!w.pane->latest()->fleet.evaluation.total_s);
        QCOMPARE(w.pane->latest()->fleet.reason,std::string("Stopped by operator"));
        w.start->click();
        widget<QPushButton>(w,"hybridReset")->click();
        QVERIFY(!w.pane->latest() && !w.pane->running() && w.mode->isEnabled());
        w.pace->setCurrentIndex(3);
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY(w.pane->latest() && w.pane->latest()->fleet.evaluation.total_s);
    }

    void faultsAndEvidence() {
        Window w;
        const QStringList faults{"Emergency","Link timeout","Missing","Stale","Contradictory"};
        for (int i=1;i<=5;++i) {
            w.script->setCurrentIndex(i);
            w.start->click();
            QTRY_VERIFY(!w.pane->running());
            QVERIFY2(w.pane->latest(),qPrintable(w.status->text()));
            const auto& v=*w.pane->latest();
            QVERIFY(w.status->text().contains(faults.at(i-1)));
            QVERIFY(!v.current && v.last_valid && !v.secured);
            QVERIFY(v.work && v.work->visit==2 && v.faults==1);
            QVERIFY(v.last_action==physical::Action::stop_and_inhibit);
            QVERIFY(!v.fleet.evaluation.total_s && v.fleet.terminal && v.fleet.released_originals==3);
            QVERIFY(v.riders.front().attempt.stage==AttemptStage::onboard);
            if (i>=3) QCOMPARE(w.monitor->topLevelItem(7)->text(1),faults.at(i-1));
            if (i==1) {
                QCOMPARE(v.fleet.virtual_time_s,0.430);
                QCOMPARE(v.last_valid->acquired_ms,420u);
                QCOMPARE(v.fleet.evaluation.completed,0u);
                QCOMPARE(v.work->floor,2);
                QVERIFY(w.monitor->topLevelItem(2)->text(1)=="Unknown");
                w.capture("hybrid-emergency");
            }
        }
        w.script->setCurrentIndex(8);
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY(w.pane->latest() && !w.pane->latest()->current);
        QCOMPARE(w.monitor->topLevelItem(7)->text(1),QString("Invalid"));
        for (int i : {6,7}) {
            w.script->setCurrentIndex(i);
            w.start->click();
            QTRY_VERIFY(!w.pane->running());
            QVERIFY(w.pane->latest());
            QCOMPARE(w.pane->latest()->fleet.evaluation.total_s.has_value(),i==6);
            if (i==7) QVERIFY(w.pane->latest()->fleet.evaluation.completed>w.pane->latest()->exited);
        }
    }

    void profilesAndGeometry() {
        Window w;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path=w.file(1)->text();
        const auto config=w.file(0)->text();
        auto c=QJsonDocument::fromJson(readFile(config)).object();
        auto b=c["building"].toObject();
        auto cars=b["elevators"].toArray();
        auto m=QJsonDocument::fromJson(readFile(path)).object();
        auto meta=m["meta"].toObject();
        meta["elevator"]="Lift";
        m["meta"]=meta;
        auto geometry=m["geometry"].toObject();
        geometry["floors"]=QJsonArray{QJsonObject{{"id",-1},{"mm",0}},QJsonObject{{"id",0},{"mm",100}},
                                       QJsonObject{{"id",2},{"mm",300}}};
        m["geometry"]=geometry;
        replaceFile(w.file(1),dir.filePath("mock.json"),QJsonDocument(m).toJson());
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY(!w.pane->latest() && w.status->text().contains("named mock car"));
        w.file(1)->setText(TEMPLATE_PATH);
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY(!w.pane->latest() && w.status->text().contains("unavailable"));
        w.file(1)->setText(dir.filePath("mock.json"));
        const QJsonArray floors{-1,0,2};
        b["floors"]=floors;
        for (int i=0;i<3;++i) {
            auto e=cars.at(i).toObject();
            e["floors"]=floors;
            e["initial_floor"]=floors.at(i);
            e["id"]=QStringList{"East","Lift","West"}.at(i);
            cars[i]=e;
        }
        b["elevators"]=cars;
        c["building"]=b;
        replaceFile(w.file(0),dir.filePath("building.json"),QJsonDocument(c).toJson());
        replaceFile(w.file(2),dir.filePath("calls.csv"),"request_id,time_s,src,dst\nAlt,0,0,-1\n");
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY2(w.pane->latest(),qPrintable(w.status->text()));
        auto v=w.pane->latest();
        QVERIFY(v->fleet.floor_labels==std::vector<Floor>({-1,0,2}));
        QVERIFY(v->mock_id=="Lift" && v->fleet.elevators.at(1).id=="Lift");
        QVERIFY(v->fleet.elevators.at(1).physical.position < -0.97 && v->exited==1);
        QVERIFY(widget<QTreeWidget>(w,"hybridVisits")->topLevelItem(1)->text(0).contains("Lift · Mock"));
    }

    void originalAndRetry() {
        Window w;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto cfg=QJsonDocument::fromJson(readFile(w.file(0)->text())).object();
        auto building=cfg["building"].toObject();
        auto cars=building["elevators"].toArray();
        auto first=cars.at(0).toObject();
        first["max_weight_kg"]=60;
        cars[0]=first;
        auto second=cars.at(1).toObject();
        second["initial_floor"]=0;
        cars[1]=second;
        building["elevators"]=cars;
        cfg["building"]=building;
        replaceFile(w.file(0),dir.filePath("capacity.json"),QJsonDocument(cfg).toJson());
        replaceFile(w.file(2),dir.filePath("retry.csv"),"request_id,time_s,src,dst\nRetry1,0.125,0,2\n");
        w.start->click();
        QTRY_VERIFY(!w.pane->running());
        QVERIFY2(w.pane->latest(),qPrintable(w.status->text()));
        const auto& v=*w.pane->latest();
        QVERIFY(v.riders.size()==2 && v.exited==1 && v.fleet.evaluation.originals==1);
        auto* table=widget<QTreeWidget>(w,"hybridRiders");
        QCOMPARE(table->topLevelItem(0)->text(4),QString("Pickup failed"));
        QCOMPARE(table->topLevelItem(1)->text(0),QString("Retry1"));
        QCOMPARE(table->topLevelItem(1)->text(1),QString("Retry2"));
        QCOMPARE(table->topLevelItem(1)->text(4),QString("Exited"));
    }

    void allPlaybackRates() {
        Window w;
        const auto input=std::get<GuiImport>(prepareGuiImport(w.file(0)->text(),w.file(2)->text(),0));
        const auto m=physical::mock::parseMock(readFile(w.file(1)->text()).toStdString());
        const auto reference=std::get<hybrid::Report>(hybrid::run(input->config,m,input->originals,
                                                                  AllocationPolicy::estimated_destination));
        for (int pace : {0,1,2,3}) {
            w.pace->setCurrentIndex(pace);
            w.start->click();
            QTRY_VERIFY_WITH_TIMEOUT(!w.pane->running(),60000);
            const auto v=w.pane->latest();
            QVERIFY(v && v->fleet.terminal && v->fleet.evaluation.total_s && v->exited==5);
            QCOMPARE(v->fleet.virtual_time_s,reference.end_s);
            QCOMPARE(*v->fleet.evaluation.total_s,*reference.evaluation.total_s);
            QCOMPARE(v->fleet.journal_size,reference.journal.records().size());
            QCOMPARE(v->riders.size(),reference.registry.attempts().size());
            for (const auto& rider : v->riders) {
                const auto& a=reference.registry.attempts().at(rider.attempt.request.request_id);
                QVERIFY(rider.attempt.elevator==a.elevator && rider.attempt.stage==a.stage);
            }
        }
    }

    void rapidControlsAndPendingResults() {
        Window w;
        auto* reset=widget<QPushButton>(w,"hybridReset");
        auto* stop=widget<QPushButton>(w,"hybridStop");
        w.pace->setCurrentIndex(0);
        for (int i=0;i<5;++i) {
            w.start->click();
            w.start->click();
            QCOMPARE(w.pane->findChildren<QThread*>().size(),1);
            stop->click();
            reset->click();
            QVERIFY(!w.pane->running() && !w.pane->latest() && w.mode->isEnabled());
        }
        w.pace->setCurrentIndex(3);
        for (int script : {0,1}) {
            w.script->setCurrentIndex(script);
            w.start->click();
            // Hold the event loop until publication, then race Reset against the first poll.
            QVERIFY(widget<QThread>(w,"hybridWorker")->wait(5000));
            QVERIFY(!w.pane->latest());
            reset->click();
            auto v=w.pane->latest();
            QVERIFY(v && v->fleet.terminal && !w.pane->running());
            QCOMPARE(v->fleet.evaluation.total_s.has_value(),script==0);
            if (script) QVERIFY(v->fault==physical::Reason::emergency && v->work && !v->current);
            reset->click();
            QVERIFY(!w.pane->latest());
        }
    }

    void extendedFleet() {
        Window w;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray requests="request_id,time_s,src,dst\n";
        for (int i=0; i<256; ++i)
            requests+=QString("R%1,%2,0,1\n").arg(i,3,10,QChar('0')).arg(i*8).toUtf8();
        replaceFile(w.file(2),dir.filePath("extended.csv"),requests);
        int pulses=0;
        QTimer heartbeat;
        connect(&heartbeat,&QTimer::timeout,&w.window,[&]{++pulses;});
        QElapsedTimer elapsed;
        elapsed.start();
        heartbeat.start(10);
        w.start->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.pane->running(),30000);
        heartbeat.stop();
        const auto v=w.pane->latest();
        QVERIFY2(v && v->fleet.evaluation.total_s,qPrintable(w.status->text()));
        QCOMPARE(v->exited,256u);
        QCOMPARE(v->fleet.attempts,256u);
        QCOMPARE(widget<QTreeWidget>(w,"hybridRiders")->topLevelItemCount(),256);
        QVERIFY(v->fleet.journal_size<=16384);
        qInfo() << "Extended run: elapsed ms, timer callbacks, records, virtual seconds"
                << elapsed.elapsed() << pulses << v->fleet.journal_size << v->fleet.virtual_time_s;
    }

    void closeWhileRunning() {
        Window w;
        w.pace->setCurrentIndex(0);
        w.start->click();
        QTRY_VERIFY(w.pane->latest());
        QElapsedTimer clock;
        clock.start();
        w.window.close();
        QVERIFY(!w.pane->running() && clock.elapsed()<2000);
    }
};
QTEST_MAIN(HybridGuiTests)
#include "qt_hybrid_tests.moc"
