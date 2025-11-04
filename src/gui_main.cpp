#include <QApplication>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>
#include <QWidget>

#include <optional>
#include <utility>
#include <vector>
#include <cmath>
#include <algorithm>

#include <geometry.h>
#include <poly.h>
#include <boolean_ops.h>

static QPainterPath polyToPath(const Poly &p) {
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    for (const auto &loop : p.loops) {
        if (loop.size() < 3) continue;
        QPolygonF poly;
        poly.reserve(static_cast<int>(loop.size()));
        for (const auto &pt : loop) poly << QPointF(pt.x, pt.y);
        path.addPolygon(poly); // 自动闭合
    }
    return path;
}

class PolygonCanvas : public QWidget {
    Q_OBJECT
public:
    enum class DisplayMode {
        Both,       // 显示 A 和 B（不叠加结果）
        OnlyA,      // 仅 A
        OnlyB,      // 仅 B
        OnlyResult  // 仅结果
    };

    explicit PolygonCanvas(QWidget *parent = nullptr)
        : QWidget(parent) {
        setMinimumSize(500, 360);
        setMouseTracking(true);
        setAutoFillBackground(true);
    }

    void setPolys(const std::optional<Poly> &A, const std::optional<Poly> &B) {
        polyA = A; polyB = B;
        result.reset();
        resultLabel.clear();
        updateBoundingRect();
        update();
    }

    void setResult(const Poly &R, const QString &label) {
        result = R;
        resultLabel = label;
        // updateBoundingRect();
        update();
    }

    void clearResult() {
        result.reset();
        resultLabel.clear();
        updateBoundingRect();
        update();
    }

    void setDisplayMode(DisplayMode m) {
        displayMode = m;
        // updateBoundingRect();
        update();
    }

protected:
    void paintEvent(QPaintEvent *e) override {
        QWidget::paintEvent(e);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), Qt::white);

        if (!boundingRect.has_value()) {
            painter.setPen(QPen(Qt::darkGray, 0));
            painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("空集"));
            return;
        }

        // 将世界坐标 bbox 映射到窗口
        painter.setTransform(worldToView());

        drawAxes(painter);

        const bool showA = (displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyA);
        const bool showB = (displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyB);
        const bool showR = (displayMode == DisplayMode::OnlyResult);

        if (showA && polyA.has_value()) {
            drawPoly(painter, *polyA, QColor(40, 80, 255, 60), QColor(20, 20, 160));
        }
        if (showB && polyB.has_value()) {
            drawPoly(painter, *polyB, QColor(60, 180, 60, 60), QColor(10, 120, 10));
        }
        if (showR && result.has_value()) {
            drawPoly(painter, *result, QColor(240, 100, 200, 90), QColor(160, 0, 120));
        }

        // 右上角标签
        painter.resetTransform();
        if (!resultLabel.isEmpty()) {
            painter.setPen(Qt::black);
            painter.drawText(QRect(0, 0, width() - 10, 30),
                             Qt::AlignRight | Qt::AlignVCenter,
                             resultLabel);
        }
    }

private:
    // —— 绘制工具 —— //
    static void drawPoly(QPainter &p, const Poly &poly, const QColor &fill, const QColor &stroke) {
        QPainterPath path = polyToPath(poly);
        path.setFillRule(Qt::OddEvenFill);
        p.setBrush(fill);
        p.setPen(QPen(stroke, 0.0));
        p.drawPath(path);
    }

    // static void drawAxes(QPainter &p) {
    //     // 画零轴（虚线），仅在 bbox 覆盖原点时显示
    //     QRectF vr = p.transform().inverted().mapRect(QRectF(0,0,p.device()->width(), p.device()->height()));
    //     const double L = vr.left(), R = vr.right(), T = vr.top(), B = vr.bottom();
    //     const bool showX = (T <= 0.0 && B >= 0.0);
    //     const bool showY = (L <= 0.0 && R >= 0.0);

    //     if (!showX && !showY) return;

    //     QPen pen(QColor(110,110,110));
    //     pen.setStyle(Qt::DotLine);
    //     pen.setWidthF(0.0);
    //     p.setPen(pen);
    //     p.setBrush(Qt::NoBrush);
    //     if (showX) p.drawLine(QPointF(L, 0.0), QPointF(R, 0.0));
    //     if (showY) p.drawLine(QPointF(0.0, T), QPointF(0.0, B));
    // }

    static void drawAxes(QPainter &p) {
        QRectF vr = p.transform().inverted().mapRect(
            QRectF(0,0,p.device()->width(), p.device()->height()));
        const double L = vr.left(), R = vr.right(), T = vr.top(), B = vr.bottom();

        QPen pen(QColor(110,110,110)); pen.setStyle(Qt::DotLine); pen.setWidthF(0.0);
        p.setPen(pen); p.setBrush(Qt::NoBrush);

        // 轴线（仅当穿过视域时）
        if (T <= 0.0 && B >= 0.0) p.drawLine(QPointF(L,0), QPointF(R,0)); // X 轴
        if (L <= 0.0 && R >= 0.0) p.drawLine(QPointF(0,T), QPointF(0,B)); // Y 轴

        // 刻度（每 1 个单位）
        p.setPen(QPen(QColor(150,150,150), 0.0));
        for (int x = std::ceil(L); x <= std::floor(R); ++x) {
            p.drawLine(QPointF(x, -0.08), QPointF(x, 0.08));
        }
        for (int y = std::ceil(T); y <= std::floor(B); ++y) {
            p.drawLine(QPointF(-0.08, y), QPointF(0.08, y));
        }

        // 数字（切回屏幕坐标再画）
        p.save(); p.resetTransform();
        p.setPen(QPen(QColor(80,80,80)));
        p.drawText(15, 20, "x→");
        p.drawText(15, 40, "y↑");
        p.restore();
    }

    // 计算画布变换：把 bbox 带点边距映射到窗口
    // QTransform worldToView() const {
    //     const QRectF &b = *boundingRect;
    //     const double pad = 0.06; // 6% 边距
    //     const double w = width(), h = height();
    //     const double bw = b.width(), bh = b.height();

    //     const double sx = (w * (1.0 - 2*pad)) / (bw > 0 ? bw : 1);
    //     const double sy = (h * (1.0 - 2*pad)) / (bh > 0 ? bh : 1);
    //     const double s  = std::min(sx, sy);

    //     const double ox = (w - s*bw) * 0.5 - s * b.left();
    //     const double oy = (h - s*bh) * 0.5 - s * b.top();

    //     QTransform t;
    //     t.translate(ox, oy);
    //     t.scale(s, s);
    //     return t;
    // }

    QTransform worldToView() const {
        const QRectF &b = *boundingRect;
        const double pad = 0.06;
        const double w = width(), h = height();
        const double bw = b.width(), bh = b.height();
        const double s  = std::min( (w*(1-2*pad))/(bw>0?bw:1),
                                    (h*(1-2*pad))/(bh>0?bh:1) );

        // 先把世界的 “bbox 左下角” 对齐到窗口中的绘制区域左下角
        const double bx_min = b.left();
        const double by_min = b.top();
        const double by_max = b.top() + b.height(); // bottom()

        // 由于我们要把 Y 翻转（scaleY = -s），所以应把“世界的下边 by_min”
        // 对齐到视图中对应位置：先平移到左下角，再翻转
        const double tx = (w - s*bw)*0.5 - s*bx_min;
        const double ty = (h - s*bh)*0.5 + s*by_max; // 注意：这里用 by_max

        QTransform t;
        t.translate(tx, ty);
        t.scale(s, -s);  // ★ Y 轴向上
        return t;
    }

    void updateBoundingRect() {
        bool has = false;
        double minX = 0, minY = 0, maxX = 0, maxY = 0;

        const bool showA = (displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyA);
        const bool showB = (displayMode == DisplayMode::Both || displayMode == DisplayMode::OnlyB);
        const bool showR = (displayMode == DisplayMode::OnlyResult);

        auto extend = [&](const std::optional<Poly> &P){
            if (!P || P->loops.empty()) return;
            const auto &bb = P->bbox; // pair<Pd,Pd>
            const double x1 = bb.first.x, y1 = bb.first.y;
            const double x2 = bb.second.x, y2 = bb.second.y;
            if (!has) { minX = x1; minY = y1; maxX = x2; maxY = y2; has = true; }
            else {
                minX = std::min(minX, x1); minY = std::min(minY, y1);
                maxX = std::max(maxX, x2); maxY = std::max(maxY, y2);
            }
        };

        if (showA) extend(polyA);
        if (showB) extend(polyB);
        if (showR) extend(result);

        boundingRect = has ? std::optional<QRectF>(QRectF(minX, minY, maxX-minX, maxY-minY))
                           : std::nullopt;
    }

private:
    DisplayMode displayMode = DisplayMode::Both;
    std::optional<Poly> polyA;
    std::optional<Poly> polyB;
    std::optional<Poly> result;
    QString resultLabel;
    std::optional<QRectF> boundingRect;
};


// ================= 主窗口 =================
class PolygonMainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit PolygonMainWindow(QWidget *parent = nullptr)
        : QMainWindow(parent) {
        setWindowTitle(QStringLiteral("布尔运算演示"));

        auto *central = new QWidget(this);
        auto *root = new QHBoxLayout(central);

        // 左侧：控制面板
        auto *controls = new QVBoxLayout();
        auto *groupLoad = new QGroupBox(QStringLiteral("载入"));
        auto *loadLayout = new QVBoxLayout(groupLoad);
        auto *btnLoadA = new QPushButton(QStringLiteral("加载 A"));
        auto *btnLoadB = new QPushButton(QStringLiteral("加载 B"));
        loadLayout->addWidget(btnLoadA);
        loadLayout->addWidget(btnLoadB);

        auto *groupOp = new QGroupBox(QStringLiteral("布尔运算"));
        auto *opLayout = new QVBoxLayout(groupOp);
        auto *btnUnion = new QPushButton(QStringLiteral("并集 A ∪ B"));
        auto *btnInter = new QPushButton(QStringLiteral("交集 A ∩ B"));
        auto *btnDiff  = new QPushButton(QStringLiteral("差集 A − B"));
        auto *btnDiff2  = new QPushButton(QStringLiteral("差集 B - A"));
        opLayout->addWidget(btnUnion);
        opLayout->addWidget(btnInter);
        opLayout->addWidget(btnDiff);
        opLayout->addWidget(btnDiff2);

        auto *groupShow = new QGroupBox(QStringLiteral("显示"));
        auto *showLayout = new QVBoxLayout(groupShow);
        auto *radBoth  = new QRadioButton(QStringLiteral("显示 A + B"));
        auto *radOnlyA = new QRadioButton(QStringLiteral("仅显示 A"));
        auto *radOnlyB = new QRadioButton(QStringLiteral("仅显示 B"));
        auto *radOnlyR = new QRadioButton(QStringLiteral("仅显示结果"));
        radBoth->setChecked(true);
        showLayout->addWidget(radBoth);
        showLayout->addWidget(radOnlyA);
        showLayout->addWidget(radOnlyB);
        showLayout->addWidget(radOnlyR);

        controls->addWidget(groupLoad);
        controls->addWidget(groupOp);
        controls->addWidget(groupShow);
        controls->addStretch();

        // 右侧：画布
        canvas = new PolygonCanvas(this);

        root->addLayout(controls, 0);
        root->addWidget(canvas, 1);
        setCentralWidget(central);

        // —— 连接 —— //
        connect(btnLoadA, &QPushButton::clicked, this, [this](){
            const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("选择多边形 A"), QString(), QStringLiteral("文本 (*.txt);;所有文件 (*)"));
            if (file.isEmpty()) return;
            try {
                Poly A(std::string(file.toUtf8().constData()));
                polyA = A;
                canvas->setPolys(polyA, polyB);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("读取失败"), QString::fromUtf8(e.what()));
            }
        });

        connect(btnLoadB, &QPushButton::clicked, this, [this](){
            const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("选择多边形 B"), QString(), QStringLiteral("文本 (*.txt);;所有文件 (*)"));
            if (file.isEmpty()) return;
            try {
                Poly B(std::string(file.toUtf8().constData()));
                polyB = B;
                canvas->setPolys(polyA, polyB);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("读取失败"), QString::fromUtf8(e.what()));
            }
        });

        auto requireAB = [this]() -> bool {
            if (!polyA || !polyB) {
                QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先加载 A 和 B。"));
                return false;
            }
            return true;
        };

        connect(btnUnion, &QPushButton::clicked, this, [this, requireAB](){
            if (!requireAB()) return;
            try {
                Poly R = poly_union(*polyA, *polyB);
                canvas->setResult(R, QStringLiteral("结果：并集 A∪B"));
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyResult);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("运算失败"), QString::fromUtf8(e.what()));
            }
        });

        connect(btnInter, &QPushButton::clicked, this, [this, requireAB](){
            if (!requireAB()) return;
            try {
                Poly R = poly_intersect(*polyA, *polyB);
                canvas->setResult(R, QStringLiteral("结果：交集 A∩B"));
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyResult);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("运算失败"), QString::fromUtf8(e.what()));
            }
        });

        connect(btnDiff, &QPushButton::clicked, this, [this, requireAB](){
            if (!requireAB()) return;
            try {
                Poly R = poly_difference(*polyA, *polyB);
                canvas->setResult(R, QStringLiteral("结果：差集 A−B"));
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyResult);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("运算失败"), QString::fromUtf8(e.what()));
            }
        });



        connect(btnDiff2, &QPushButton::clicked, this, [this, requireAB](){
            if (!requireAB()) return;
            try {
                Poly R = poly_difference(*polyB, *polyA);
                canvas->setResult(R, QStringLiteral("结果：差集 B−A"));
                canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyResult);
            } catch (const std::exception &e) {
                QMessageBox::warning(this, QStringLiteral("运算失败"), QString::fromUtf8(e.what()));
            }
        });

        // 显示模式
        connect(radBoth,  &QRadioButton::toggled, this, [this](bool on){ if (on) canvas->setDisplayMode(PolygonCanvas::DisplayMode::Both); });
        connect(radOnlyA, &QRadioButton::toggled, this, [this](bool on){ if (on) canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyA); });
        connect(radOnlyB, &QRadioButton::toggled, this, [this](bool on){ if (on) canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyB); });
        connect(radOnlyR, &QRadioButton::toggled, this, [this](bool on){ if (on) canvas->setDisplayMode(PolygonCanvas::DisplayMode::OnlyResult); });
    }

private:
    PolygonCanvas *canvas = nullptr;
    std::optional<Poly> polyA;
    std::optional<Poly> polyB;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    PolygonMainWindow w;
    w.resize(980, 640);
    w.show();
    return app.exec();
}

#include "gui_main.moc"
