#pragma once
#include "smartelevator/presentation_mailbox.hpp"
#include <QGraphicsView>

namespace smartelevator {
QString phaseName(PhysicalPhase phase);

class BuildingView final : public QGraphicsView {
public:
    explicit BuildingView(QWidget* parent=nullptr);
    void present(const PresentationFrame& frame);
    void presentHybrid(const PresentationFrame&, const std::string& mock, QString motion, bool available);
    void clear();
protected:
    void drawBackground(QPainter* painter, const QRectF& exposed) override;
    bool viewportEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
private:
    std::string mock_;
    QString motion_;
    bool available_ = true;
    void layoutScene();
    std::optional<PresentationFrame> frame_;
};
} // namespace smartelevator
