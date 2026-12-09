// SPDX-License-Identifier: GPL-3.0-only
#include "HomeScreen.h"

#include <QBoxLayout>
#include <QFileInfo>
#include <QFrame>
#include <QLabel>
#include <QListView>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QtMath>

#include "Application.h"
#include "BaseInstance.h"
#include "BuildConfig.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "icons/IconList.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/skins/SkinModel.h"
#include "net/Download.h"
#include "settings/SettingsObject.h"
#include "tasks/Task.h"

namespace {
const QColor kBgTop(96, 62, 158);
const QColor kBgBottom(58, 36, 104);
const QColor kPurple(167, 120, 255);

QString homeStyle()
{
    return QStringLiteral(R"(
QFrame#topBar { background: #17161d; border-bottom: 2px solid #0c0b10; }
QLabel#brand { color: white; font-size: 14px; font-weight: 800; letter-spacing: 1px; }
QFrame#accountChip { background: #26242f; border: 2px solid #0c0b10; border-radius: 4px; }
QLabel#accountName { color: white; font-size: 13px; font-weight: 700; }
QLabel#accountSub { color: #9a94b8; font-size: 10px; }
QPushButton#topBtn { background: #26242f; color: #e8e4ff; border: 2px solid #0c0b10;
  border-radius: 4px; padding: 6px 14px; font-weight: 700; }
QPushButton#topBtn:hover { background: #3a3550; }
QPushButton#changeCharBtn { background: #2c2840; color: #d9ccff; border: 2px solid #0c0b10;
  border-radius: 4px; padding: 8px 18px; font-weight: 700; }
QPushButton#changeCharBtn:hover { background: #43395f; }
QFrame#playCard { background: #2563a8; border: 3px solid #0c0b10; border-radius: 6px; }
QLabel#cardCaption { color: #bcd6f5; font-size: 10px; font-weight: 800; letter-spacing: 1px; }
QLabel#instName { color: white; font-size: 20px; font-weight: 800; }
QLabel#instInfo { color: #cfe3fa; font-size: 11px; }
QPushButton#playBtn { background: #a778ff; color: #17122b; border: 3px solid #0c0b10;
  border-radius: 6px; font-size: 22px; font-weight: 900; padding: 14px 42px; }
QPushButton#playBtn:hover { background: #bb93ff; }
QPushButton#playBtn:pressed { background: #9a6cf0; }
QPushButton#playBtn:disabled { background: #5a5470; color: #2c2840; }
QPushButton#addBtn { background: #26242f; color: #e8e4ff; border: 2px solid #0c0b10;
  border-radius: 4px; padding: 8px; font-weight: 700; }
QPushButton#addBtn:hover { background: #3a3550; }
QListView#instList { background: rgba(18,14,30,140); border: 2px solid #0c0b10;
  border-radius: 6px; color: #efeaff; outline: none; }
QListView#instList::item:selected { background: #a778ff; color: #17122b; }
QListView#instList::item:hover { background: #3a3550; }
QLabel#listCaption { color: #cabdff; font-size: 10px; font-weight: 800; letter-spacing: 1px; }
)");
}

class HomeListDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return QSize(180, 56); }
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        p->save();
        if (opt.state & QStyle::State_Selected) {
            p->fillRect(opt.rect, kPurple);
            p->setPen(QColor(23, 18, 43));
        } else if (opt.state & QStyle::State_MouseOver) {
            p->fillRect(opt.rect, QColor(58, 53, 80));
            p->setPen(QColor(239, 234, 255));
        } else {
            p->setPen(QColor(239, 234, 255));
        }
        opt.icon.paint(p, QRect(opt.rect.left() + 8, opt.rect.top() + 8, 40, 40));
        QFont f = opt.font;
        f.setBold(true);
        p->setFont(f);
        QRect tr = opt.rect.adjusted(56, 0, -6, 0);
        p->drawText(tr, Qt::AlignVCenter, p->fontMetrics().elidedText(opt.text, Qt::ElideRight, tr.width()));
        p->restore();
    }
};
}  // namespace

// ---------------- HomeCharacterView ----------------
HomeCharacterView::HomeCharacterView(QWidget* parent) : SkinOpenGLWindow(nullptr, kBgTop)
{
    setParent(parent);
}

void HomeCharacterView::initializeGL()
{
    SkinOpenGLWindow::initializeGL();
    const int S = 512;
    QImage bg(S, S, QImage::Format_RGB888);
    QPainter p(&bg);
    QRadialGradient g(S / 2., S / 2., S * 0.75);
    g.setColorAt(0, kBgTop.lighter(130));
    g.setColorAt(1, kBgBottom);
    p.fillRect(bg.rect(), g);
    p.translate(S / 2., S / 2.);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 14));
    for (int i = 0; i < 24; i += 2) {
        QPolygonF ray;
        ray << QPointF(0, 0);
        double a1 = qDegreesToRadians(i * 15.0);
        double a2 = qDegreesToRadians((i + 1) * 15.0);
        ray << QPointF(qCos(a1) * S, qSin(a1) * S) << QPointF(qCos(a2) * S, qSin(a2) * S);
        p.drawPolygon(ray);
    }
    p.end();
    replaceBackgroundImage(bg);
}

// ---------------- HomeSkinProvider ----------------
HomeSkinProvider::HomeSkinProvider(QObject* parent) : QObject(parent)
{
    APPLICATION->settings()->getOrRegisterSetting("LauncherCharacterSkin", QString());
    reload();
}

QImage HomeSkinProvider::steveTexture()
{
    QImage img(64, 64, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    auto fill = [&](int x, int y, int w, int h, QColor c) { p.fillRect(x, y, w, h, c); };
    QColor skinC(180, 132, 98), hair(58, 37, 16), shirt(0, 150, 152), pants(60, 50, 124), shoes(90, 90, 90),
        eyes(255, 255, 255), pupil(80, 50, 160), mouth(120, 70, 50);
    fill(0, 0, 32, 16, hair);
    fill(8, 8, 8, 8, skinC);
    fill(8, 8, 8, 2, hair);
    fill(10, 12, 2, 1, eyes);
    fill(13, 12, 2, 1, eyes);
    fill(11, 12, 1, 1, pupil);
    fill(13, 12, 1, 1, pupil);
    fill(11, 14, 2, 1, mouth);
    fill(16, 16, 24, 16, shirt);
    fill(40, 16, 16, 16, skinC);
    fill(40, 16, 16, 4, shirt);
    fill(0, 16, 16, 16, pants);
    fill(0, 28, 16, 4, shoes);
    p.end();
    return img;
}

bool HomeSkinProvider::loadLocal()
{
    auto path = APPLICATION->settings()->get("LauncherCharacterSkin").toString();
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        SkinModel s(path);
        if (s.isValid()) {
            m_skin = s;
            return true;
        }
    }
    return false;
}

void HomeSkinProvider::fetchAccountSkin()
{
    auto acct = APPLICATION->accounts()->defaultAccount();
    if (!acct)
        return;
    const auto& skin = acct->accountData()->minecraftProfile.skin;
    if (!skin.data.isEmpty()) {
        QImage img;
        if (img.loadFromData(skin.data, "PNG")) {
            auto tmp = FS::PathCombine(APPLICATION->dataRoot(), "launcher_character_cache.png");
            if (img.save(tmp)) {
                SkinModel s(tmp);
                if (s.isValid()) {
                    s.setModel(skin.variant.toUpper() == "SLIM" ? SkinModel::SLIM : SkinModel::CLASSIC);
                    m_skin = s;
                    emit skinChanged();
                    return;
                }
            }
        }
    }
    if (skin.url.isEmpty() || m_fetchUrl == skin.url)
        return;
    m_fetchUrl = skin.url;
    auto path = FS::PathCombine(APPLICATION->dataRoot(), "launcher_character_cache.png");
    auto dl = Net::Download::makeFile(QUrl(skin.url), path);
    connect(dl.get(), &Task::succeeded, this, [this, path, variant = skin.variant] {
        SkinModel s(path);
        if (s.isValid()) {
            s.setModel(variant.toUpper() == "SLIM" ? SkinModel::SLIM : SkinModel::CLASSIC);
            m_skin = s;
            emit skinChanged();
        }
    });
    dl->start();
}

void HomeSkinProvider::reload()
{
    if (!loadLocal())
        fetchAccountSkin();
    emit skinChanged();
}

SkinModel* HomeSkinProvider::getSelectedSkin()
{
    if (m_skin.isValid())
        return &m_skin;
    static SkinModel steve;
    if (!steve.isValid()) {
        auto path = FS::PathCombine(APPLICATION->dataRoot(), "launcher_steve_fallback.png");
        if (steveTexture().save(path))
            steve = SkinModel(path);
    }
    return steve.isValid() ? &steve : nullptr;
}

// ---------------- HomeScreen ----------------
HomeScreen::HomeScreen(QAbstractItemModel* model, QWidget* parent) : QWidget(parent)
{
    setObjectName("homeRoot");
    setStyleSheet(homeStyle());

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* top = new QFrame(this);
    top->setObjectName("topBar");
    top->setFixedHeight(56);
    auto* tl = new QHBoxLayout(top);
    tl->setContentsMargins(14, 8, 14, 8);

    auto* brand = new QLabel(BuildConfig.LAUNCHER_DISPLAYNAME.toUpper(), top);
    brand->setObjectName("brand");
    tl->addWidget(brand);
    tl->addStretch(1);

    auto* chip = new QFrame(top);
    chip->setObjectName("accountChip");
    auto* cl = new QHBoxLayout(chip);
    cl->setContentsMargins(8, 4, 10, 4);
    m_accountFace = new QLabel(chip);
    m_accountFace->setFixedSize(32, 32);
    cl->addWidget(m_accountFace);
    auto* names = new QVBoxLayout();
    names->setSpacing(0);
    m_accountName = new QLabel(chip);
    m_accountName->setObjectName("accountName");
    auto* sub = new QLabel(tr("Аккаунт"), chip);
    sub->setObjectName("accountSub");
    names->addWidget(m_accountName);
    names->addWidget(sub);
    cl->addLayout(names);
    tl->addWidget(chip);

    auto* accBtn = new QPushButton(QStringLiteral("▾"), top);
    accBtn->setObjectName("topBtn");
    accBtn->setFixedWidth(36);
    connect(accBtn, &QPushButton::clicked, this, &HomeScreen::accountsRequested);
    tl->addWidget(accBtn);

    auto* settingsBtn = new QPushButton(QStringLiteral("⚙  ") + tr("Настройки"), top);
    settingsBtn->setObjectName("topBtn");
    connect(settingsBtn, &QPushButton::clicked, this, &HomeScreen::settingsRequested);
    tl->addWidget(settingsBtn);
    root->addWidget(top);

    auto* center = new QHBoxLayout();
    center->setContentsMargins(14, 14, 14, 0);
    center->setSpacing(14);

    auto* left = new QVBoxLayout();
    auto* listCaption = new QLabel(tr("МОИ СБОРКИ"), this);
    listCaption->setObjectName("listCaption");
    left->addWidget(listCaption);
    m_list = new QListView(this);
    m_list->setObjectName("instList");
    m_list->setModel(model);
    m_list->setItemDelegate(new HomeListDelegate(this));
    m_list->setFixedWidth(210);
    m_list->setIconSize(QSize(40, 40));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(m_list, &QListView::doubleClicked, this, [this](const QModelIndex&) { emit playRequested(); });
    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex&, const QModelIndex&) { onSelectionChanged(); });
    left->addWidget(m_list, 1);
    auto* addBtn = new QPushButton(QStringLiteral("+  ") + tr("Новая сборка"), this);
    addBtn->setObjectName("addBtn");
    connect(addBtn, &QPushButton::clicked, this, &HomeScreen::addInstanceRequested);
    left->addWidget(addBtn);
    center->addLayout(left);

    auto* charCol = new QVBoxLayout();
    charCol->addStretch(1);
    m_provider = new HomeSkinProvider(this);
    if (SkinOpenGLWindow::hasOpenGL()) {
        m_gl = new HomeCharacterView(this);
        m_gl->updateScene(m_provider->getSelectedSkin());
        m_characterContainer = QWidget::createWindowContainer(m_gl, this);
        m_characterContainer->setMinimumSize(360, 420);
        charCol->addWidget(m_characterContainer, 1);
    } else {
        m_characterFallback = new QLabel(this);
        m_characterFallback->setAlignment(Qt::AlignCenter);
        m_characterFallback->setMinimumSize(360, 420);
        charCol->addWidget(m_characterFallback, 1);
    }
    connect(m_provider, &HomeSkinProvider::skinChanged, this, [this] {
        auto* s = m_provider->getSelectedSkin();
        if (!s)
            return;
        if (m_gl) {
            m_gl->updateScene(s);
        } else if (m_characterFallback) {
            m_characterFallback->setPixmap(QPixmap::fromImage(s->getPreview())
                                             .scaled(m_characterFallback->size(), Qt::KeepAspectRatio, Qt::FastTransformation));
        }
    });
    auto* changeBtn = new QPushButton(tr("Сменить персонажа"), this);
    changeBtn->setObjectName("changeCharBtn");
    changeBtn->setToolTip(tr("Меняет персонажа только в лаунчере. Скин аккаунта не изменяется."));
    connect(changeBtn, &QPushButton::clicked, this, &HomeScreen::onChangeCharacter);
    charCol->addWidget(changeBtn, 0, Qt::AlignHCenter);
    auto* editBtn = new QPushButton(tr("Настроить сборку"), this);
    editBtn->setObjectName("changeCharBtn");
    connect(editBtn, &QPushButton::clicked, this, &HomeScreen::editInstanceRequested);
    charCol->addWidget(editBtn, 0, Qt::AlignHCenter);
    charCol->addStretch(1);
    center->addLayout(charCol, 1);
    center->addSpacing(210);
    root->addLayout(center, 1);

    auto* bottomWrap = new QHBoxLayout();
    bottomWrap->setContentsMargins(0, 18, 0, 18);
    bottomWrap->addStretch(1);
    auto* card = new QFrame(this);
    card->setObjectName("playCard");
    auto* bl = new QHBoxLayout(card);
    bl->setContentsMargins(14, 12, 14, 12);
    bl->setSpacing(14);
    m_instIcon = new QLabel(card);
    m_instIcon->setFixedSize(64, 64);
    bl->addWidget(m_instIcon);
    auto* texts = new QVBoxLayout();
    texts->setSpacing(2);
    auto* caption = new QLabel(tr("СЕГОДНЯ ИГРАЕМ"), card);
    caption->setObjectName("cardCaption");
    m_instName = new QLabel(tr("Выбери сборку"), card);
    m_instName->setObjectName("instName");
    m_instInfo = new QLabel(QString(), card);
    m_instInfo->setObjectName("instInfo");
    texts->addWidget(caption);
    texts->addWidget(m_instName);
    texts->addWidget(m_instInfo);
    bl->addLayout(texts);
    bottomWrap->addWidget(card);

    m_playBtn = new QPushButton(QStringLiteral("▶  ") + tr("Играть"), this);
    m_playBtn->setObjectName("playBtn");
    m_playBtn->setEnabled(false);
    connect(m_playBtn, &QPushButton::clicked, this, [this] {
        if (m_instance && m_instance->isRunning())
            emit killRequested();
        else
            emit playRequested();
    });
    bottomWrap->addWidget(m_playBtn);
    bottomWrap->addStretch(1);
    root->addLayout(bottomWrap);

    refreshAccount();
    updateCard();
}

void HomeScreen::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    QLinearGradient g(0, 0, 0, height());
    g.setColorAt(0, kBgTop);
    g.setColorAt(1, kBgBottom);
    p.fillRect(rect(), g);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(width() / 2., height() / 2.);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 10));
    const double R = qMax(width(), height());
    for (int i = 0; i < 24; i += 2) {
        QPolygonF ray;
        ray << QPointF(0, 0);
        double a1 = qDegreesToRadians(i * 15.0);
        double a2 = qDegreesToRadians((i + 1) * 15.0);
        ray << QPointF(qCos(a1) * R, qSin(a1) * R) << QPointF(qCos(a2) * R, qSin(a2) * R);
        p.drawPolygon(ray);
    }
}

void HomeScreen::selectIndex(const QModelIndex& proxyIndex)
{
    m_syncing = true;
    m_list->setCurrentIndex(proxyIndex);
    m_syncing = false;
}

void HomeScreen::onSelectionChanged()
{
    if (m_syncing)
        return;
    emit currentInstanceChanged(m_list->currentIndex());
}

void HomeScreen::syncFromMainWindow(BaseInstance* inst)
{
    m_instance = inst;
    updateCard();
}

void HomeScreen::updateCard()
{
    if (m_instance) {
        m_instName->setText(m_instance->name());
        m_instInfo->setText(m_instance->getStatusbarDescription());
        m_instIcon->setPixmap(APPLICATION->icons()->getIcon(m_instance->iconKey()).pixmap(64, 64));
        m_playBtn->setEnabled(m_instance->canLaunch() || m_instance->isRunning());
    } else {
        m_instName->setText(tr("Выбери сборку"));
        m_instInfo->setText(tr("или создай новую слева"));
        m_instIcon->setPixmap(APPLICATION->icons()->getIcon("grass").pixmap(64, 64));
        m_playBtn->setEnabled(false);
    }
    refreshPlayButton();
}

void HomeScreen::refreshPlayButton()
{
    if (m_instance && m_instance->isRunning())
        m_playBtn->setText(QStringLiteral("■  ") + tr("Остановить"));
    else
        m_playBtn->setText(QStringLiteral("▶  ") + tr("Играть"));
}

void HomeScreen::refreshAccount()
{
    auto acct = APPLICATION->accounts()->defaultAccount();
    if (acct) {
        m_accountName->setText(acct->displayName());
        m_accountFace->setPixmap(acct->getFace(32, 32));
    } else {
        m_accountName->setText(tr("Нет аккаунта"));
        m_accountFace->clear();
    }
    m_provider->reload();
}

void HomeScreen::onChangeCharacter()
{
    auto path = QFileDialog::getOpenFileName(this, tr("Выбери скин (PNG 64x64 или 64x32)"), QString(),
                                             tr("Скин Minecraft (*.png)"));
    if (path.isEmpty())
        return;
    SkinModel test(path);
    if (!test.isValid()) {
        QMessageBox::warning(this, tr("Не скин"), tr("Файл должен быть PNG 64x64 или 64x32."));
        return;
    }
    APPLICATION->settings()->set("LauncherCharacterSkin", path);
    m_provider->reload();
}
