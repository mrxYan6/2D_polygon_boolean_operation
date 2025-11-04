#include <QApplication>
#include <QByteArray>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainterPath>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

#include <boolean_ops.h>

class PolygonCanvas : public QWidget {
public:
    enum class DisplayMode {
        Both,
        OnlyA,
        OnlyB,
    };

    explicit PolygonCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(640, 480);
    }

    void setPolyA(std::optional<Poly> poly) {
        if (poly.has_value() && !poly->loops.empty()) {
            // Ensure the cached bounding box reflects the latest geometry
            poly->get_bbox();
        }
        polyA = std::move(poly);
        updateBoundingRect();
        update();
    }

    void setPolyB(std::optional<Poly> poly) {
        if (poly.has_value() && !poly->loops.empty()) {
            poly->get_bbox();
        }
        polyB = std::move(poly);
        updateBoundingRect();
        update();
    }

    void setResult(std::optional<Poly> poly, QString labelText) {
        if (poly.has_value() && !poly->loops.empty()) {
            poly->get_bbox();
        }
        result = std::move(poly);
        resultLabel = std::move(labelText);
        updateBoundingRect();
        update();
    }

    void setDisplayMode(DisplayMode mode) {
        if (displayMode == mode) return;
        displayMode = mode;
        updateBoundingRect();
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        QWidget::paintEvent(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), Qt::white);

        if (!boundingRect.has_value()) {
            painter.setPen(Qt::darkGray);
            painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("加载多边形 A/B 来预览"));
            return;
        }

        constexpr double margin = 30.0;
        auto targetRect = QRectF(margin, margin, width() - 2 * margin, height() - 2 * margin);

        if (targetRect.width() <= 0 || targetRect.height() <= 0) {
            return;
        }

        const auto source = boundingRect.value();
        const double scaleX = targetRect.width() / std::max(source.width(), 1e-6);
        const double scaleY = targetRect.height() / std::max(source.height(), 1e-6);
        const double scale = std::min(scaleX, scaleY);

        QTransform transform;
        transform.translate(targetRect.center().x(), targetRect.center().y());
        transform.scale(scale, -scale);
        transform.translate(-source.center().x(), -source.center().y());
        painter.setTransform(transform);

        auto drawAxes = [&]() {
            const double left = source.left();
            const double right = source.right();
            const double top = source.top();
            const double bottom = source.bottom();
            const double axisEps = 1e-9;

            QPen axisPen(QColor(140, 140, 140));
            axisPen.setWidthF(0.0);
            axisPen.setStyle(Qt::DashLine);
            painter.setPen(axisPen);
            painter.setBrush(Qt::NoBrush);

            const bool drawXAxis = (top - axisEps) <= 0.0 && (bottom + axisEps) >= 0.0;
            const bool drawYAxis = (left - axisEps) <= 0.0 && (right + axisEps) >= 0.0;

            if (drawXAxis) {
                painter.drawLine(QPointF(left, 0.0), QPointF(right, 0.0));
            }

            if (drawYAxis) {
                painter.drawLine(QPointF(0.0, top), QPointF(0.0, bottom));
            }

            if (drawXAxis && drawYAxis) {
                const double tick = std::max(right - left, bottom - top) * 0.01;
                QPen originPen(QColor(90, 90, 90));
                originPen.setWidthF(0.0);
                painter.setPen(originPen);
                painter.drawLine(QPointF(-tick, 0.0), QPointF(tick, 0.0));
                painter.drawLine(QPointF(0.0, -tick), QPointF(0.0, tick));
            }
        };

        drawAxes();

        const bool showA = displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyA;
        const bool showB = displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyB;

        auto drawPolygon = [&](const Poly &poly, const QColor &fill, const QColor &stroke) {
            QPainterPath path;
            path.setFillRule(Qt::OddEvenFill);
            for (const auto &loop : poly.loops) {
                if (loop.size() < 2) continue;
                QPolygonF polygon;
                polygon.reserve(static_cast<int>(loop.size()) + 1);
                for (const auto &pt : loop) {
                    polygon << QPointF(pt.x, pt.y);
                }
                if (!(polygon.front() == polygon.back())) {
                    polygon << polygon.front();
                }
                path.addPolygon(polygon);
            }
            painter.setPen(QPen(stroke, 0.0));
            painter.setBrush(fill);
            painter.drawPath(path);
        };

        if (showA && polyA.has_value()) {
            drawPolygon(polyA.value(), QColor(255, 0, 0, 60), QColor(180, 0, 0));
        }

        if (showB && polyB.has_value()) {
            drawPolygon(polyB.value(), QColor(0, 0, 255, 60), QColor(0, 0, 180));
        }

        if (result.has_value()) {
            drawPolygon(result.value(), QColor(0, 200, 0, 80), QColor(0, 120, 0));
        }

        if (!resultLabel.isEmpty()) {
            painter.resetTransform();
            painter.setPen(Qt::black);
            painter.drawText(QRectF(0, 0, width() - 8, 24), Qt::AlignRight | Qt::AlignVCenter, resultLabel);
        }
    }

private:
    void updateBoundingRect() {
        double minX = std::numeric_limits<double>::infinity();
        double maxX = -std::numeric_limits<double>::infinity();
        double minY = std::numeric_limits<double>::infinity();
        double maxY = -std::numeric_limits<double>::infinity();
        bool hasData = false;

        const bool showA = displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyA;
        const bool showB = displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyB;

        auto extend = [&](const std::optional<Poly> &poly) {
            if (!poly.has_value() || poly->loops.empty()) return;
            const auto &bbox = poly->bbox;
            hasData = true;
            minX = std::min(minX, bbox.first.x);
            maxX = std::max(maxX, bbox.second.x);
            minY = std::min(minY, bbox.first.y);
            maxY = std::max(maxY, bbox.second.y);
        };

        if (showA) {
            extend(polyA);
        }
        if (showB) {
            extend(polyB);
        }
        extend(result);

        if (hasData) {
            // Make sure the view volume has a non-zero extent to avoid degenerate transforms.
            constexpr double minSpan = 1e-4;
            if (maxX - minX < minSpan) {
                const double midX = 0.5 * (maxX + minX);
                minX = midX - minSpan * 0.5;
                maxX = midX + minSpan * 0.5;
            }
            if (maxY - minY < minSpan) {
                const double midY = 0.5 * (maxY + minY);
                minY = midY - minSpan * 0.5;
                maxY = midY + minSpan * 0.5;
            }
            const double width = maxX - minX;
            const double height = maxY - minY;
            constexpr double paddingRatio = 0.05;
            const double padX = std::max(width * paddingRatio, minSpan * 0.5);
            const double padY = std::max(height * paddingRatio, minSpan * 0.5);
            boundingRect = QRectF(QPointF(minX - padX, minY - padY), QPointF(maxX + padX, maxY + padY));
        } else {
            boundingRect.reset();
        }
    }

    std::optional<Poly> polyA;
    std::optional<Poly> polyB;
    std::optional<Poly> result;
    QString resultLabel;
    std::optional<QRectF> boundingRect;
    DisplayMode displayMode = DisplayMode::Both;
};

class PolygonMainWindow : public QMainWindow {
public:
    PolygonMainWindow() {
        setWindowTitle(QStringLiteral("布尔运算可视化"));
        canvas = new PolygonCanvas(this);

        auto *loadA = new QPushButton(QStringLiteral("读入多边形 A"));
        auto *loadB = new QPushButton(QStringLiteral("读入多边形 B"));
        auto *btnUnion = new QPushButton(QStringLiteral("执行并集"));
        auto *btnDiff = new QPushButton(QStringLiteral("执行差集 A-B"));
        auto *btnIntersect = new QPushButton(QStringLiteral("执行交集"));
        auto *radioShowA = new QRadioButton(QStringLiteral("仅显示多边形 A"));
        auto *radioShowB = new QRadioButton(QStringLiteral("仅显示多边形 B"));
        auto *radioShowBoth = new QRadioButton(QStringLiteral("显示多边形 A + B"));
        radioShowBoth->setChecked(true);

        auto *buttonLayout = new QVBoxLayout;
        buttonLayout->addWidget(loadA);
        buttonLayout->addWidget(loadB);
        buttonLayout->addSpacing(12);
        buttonLayout->addWidget(btnUnion);
        buttonLayout->addWidget(btnDiff);
        buttonLayout->addWidget(btnIntersect);
        buttonLayout->addSpacing(12);
        auto *displayGroup = new QGroupBox(QStringLiteral("显示模式"));
        auto *displayLayout = new QVBoxLayout;
        displayLayout->setContentsMargins(8, 6, 8, 6);
        displayLayout->addWidget(radioShowA);
        displayLayout->addWidget(radioShowB);
        displayLayout->addWidget(radioShowBoth);
        displayGroup->setLayout(displayLayout);
        buttonLayout->addWidget(displayGroup);
        buttonLayout->addStretch(1);

        auto *mainLayout = new QHBoxLayout;
        mainLayout->addWidget(canvas, 1);
        auto *controlWidget = new QWidget;
        controlWidget->setLayout(buttonLayout);
        mainLayout->addWidget(controlWidget);

        auto *central = new QWidget;
        central->setLayout(mainLayout);
        setCentralWidget(central);

        connect(loadA, &QPushButton::clicked, this, [this]() {
            loadPoly(true);
        });
        connect(loadB, &QPushButton::clicked, this, [this]() {
            loadPoly(false);
        });

        connect(radioShowA, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyA);
            }
        });
        connect(radioShowB, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyB);
            }
        });
        connect(radioShowBoth, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::Both);
            }
        });

        connect(btnUnion, &QPushButton::clicked, this, [this]() {
            if (!ensureReady()) return;
            try {
                auto resultPoly = poly_union(polyA.value(), polyB.value());
                std::optional<Poly> opt;
                if (!resultPoly.loops.empty()) {
                    opt = std::move(resultPoly);
                }
                canvas->setResult(std::move(opt), QStringLiteral("结果：并集"));
            } catch (const std::exception &ex) {
                showError(QStringLiteral("执行并集失败: %1").arg(ex.what()));
            }
        });

        connect(btnDiff, &QPushButton::clicked, this, [this]() {
            if (!ensureReady()) return;
            try {
                auto resultPoly = poly_difference(polyA.value(), polyB.value());
                std::optional<Poly> opt;
                if (!resultPoly.loops.empty()) {
                    opt = std::move(resultPoly);
                }
                canvas->setResult(std::move(opt), QStringLiteral("结果：差集 A-B"));
            } catch (const std::exception &ex) {
                showError(QStringLiteral("执行差集失败: %1").arg(ex.what()));
            }
        });

        connect(btnIntersect, &QPushButton::clicked, this, [this]() {
            if (!ensureReady()) return;
            try {
                auto resultPoly = poly_intersect(polyA.value(), polyB.value());
                std::optional<Poly> opt;
                if (!resultPoly.loops.empty()) {
                    opt = std::move(resultPoly);
                }
                canvas->setResult(std::move(opt), QStringLiteral("结果：交集"));
            } catch (const std::exception &ex) {
                showError(QStringLiteral("执行交集失败: %1").arg(ex.what()));
            }
        });
    }

private:
    void loadPoly(bool isA) {
        const QString path = QFileDialog::getOpenFileName(this,
                                                          QStringLiteral("选择多边形文件"),
                                                          QStringLiteral("case"),
                                                          QStringLiteral("文本文件 (*.txt);;所有文件 (*)"));
        if (path.isEmpty()) {
            return;
        }

        try {
            const QByteArray bytes = path.toLocal8Bit();
            Poly poly(bytes.constData());
            if (poly.loops.empty()) {
                throw std::runtime_error("文件中不存在有效的 loop 数据");
            }

            if (isA) {
                polyA = poly;
                canvas->setPolyA(polyA);
            } else {
                polyB = poly;
                canvas->setPolyB(polyB);
            }

            // Clear previous result when new input is loaded
            canvas->setResult(std::nullopt, QString());
        } catch (const std::exception &ex) {
            showError(QStringLiteral("读取多边形失败: %1").arg(ex.what()));
        }
    }

    bool ensureReady() {
        if (!polyA.has_value() || !polyB.has_value()) {
            showError(QStringLiteral("请先读入多边形 A 和 B"));
            return false;
        }
        return true;
    }

    void showError(const QString &message) {
        QMessageBox::warning(this, QStringLiteral("错误"), message);
    }

    PolygonCanvas *canvas = nullptr;
    std::optional<Poly> polyA;
    std::optional<Poly> polyB;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    PolygonMainWindow window;
    window.resize(900, 600);
    window.show();
    return app.exec();
}
