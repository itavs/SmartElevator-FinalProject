#pragma once

#include "building_view.hpp"
#include "smartelevator/hybrid_view.hpp"
#include <QWidget>
#include <array>

class QLabel;
class QLineEdit;
class QPushButton;
class QComboBox;
class QTreeWidget;
namespace smartelevator {
class HybridJob;
class HybridPane final : public QWidget {
    Q_OBJECT
public:
    explicit HybridPane(QWidget* parent = nullptr);
    ~HybridPane() override;
    void shutdown();
    bool running() const { return job_ != nullptr; }
    std::shared_ptr<const hybrid::View> latest() const { return latest_; }
signals:
    void runningChanged(bool);
private:
    void start();
    void poll();
    void clear();
    void controls(bool);
    void render();
    void status(QString, bool alert = false);
    HybridJob* job_ = nullptr;
    std::shared_ptr<const hybrid::View> latest_;
    QComboBox *policy_, *script_, *pace_;
    QPushButton *start_, *stop_, *reset_, *settings_;
    QWidget* files_;
    std::array<QLineEdit*,3> paths_{};
    BuildingView* building_;
    QLabel *status_, *heading_, *decision_, *reason_;
    std::array<QLabel*,7> values_{};
    QTreeWidget *sensors_, *riders_, *visits_, *session_;
};
} // namespace smartelevator
