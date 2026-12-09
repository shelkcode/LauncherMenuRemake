// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QImage>
#include <QWidget>

#include "ui/dialogs/skins/draw/SkinOpenGLWindow.h"

class QAbstractItemModel;
class QLabel;
class QListView;
class QPushButton;
class BaseInstance;
class SkinModel;

class HomeCharacterView : public SkinOpenGLWindow {
    Q_OBJECT
   public:
    explicit HomeCharacterView(QWidget* parent = nullptr);

   protected:
    void initializeGL() override;
};

class HomeSkinProvider : public QObject, public SkinProvider {
    Q_OBJECT
   public:
    explicit HomeSkinProvider(QObject* parent = nullptr);
    SkinModel* getSelectedSkin() override;
    QHash<QString, QImage> capes() override { return {}; }
    void reload();
   signals:
    void skinChanged();

   private:
    bool loadLocal();
    void fetchAccountSkin();
    static QImage steveTexture();
    SkinModel m_skin;
    QString m_fetchUrl;
};

class HomeScreen : public QWidget {
    Q_OBJECT
   public:
    HomeScreen(QAbstractItemModel* model, QWidget* parent = nullptr);
    void selectIndex(const QModelIndex& proxyIndex);
    void refreshAccount();
    void syncFromMainWindow(BaseInstance* inst);

   signals:
    void playRequested();
    void killRequested();
    void addInstanceRequested();
    void settingsRequested();
    void accountsRequested();
    void editInstanceRequested();
    void currentInstanceChanged(const QModelIndex& proxyIndex);

   protected:
    void paintEvent(QPaintEvent*) override;

   private slots:
    void onSelectionChanged();
    void onChangeCharacter();

   private:
    void updateCard();
    void refreshPlayButton();
    QListView* m_list = nullptr;
    QLabel* m_accountName = nullptr;
    QLabel* m_accountFace = nullptr;
    QLabel* m_instIcon = nullptr;
    QLabel* m_instName = nullptr;
    QLabel* m_instInfo = nullptr;
    QPushButton* m_playBtn = nullptr;
    QWidget* m_characterContainer = nullptr;
    QLabel* m_characterFallback = nullptr;
    HomeCharacterView* m_gl = nullptr;
    HomeSkinProvider* m_provider = nullptr;
    BaseInstance* m_instance = nullptr;
    bool m_syncing = false;
};
