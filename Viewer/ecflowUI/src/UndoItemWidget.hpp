/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_viewer_UndoItemWidget_HPP
#define ecflow_viewer_UndoItemWidget_HPP

#include <vector>

#include <QWidget>

#include "InfoPanelItem.hpp"
#include "ecflow/base/UndoTextFormat.hpp"

class QAction;
class QLabel;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class UndoProvider;

class UndoItemWidget : public QWidget, public InfoPanelItem {
    Q_OBJECT

public:
    explicit UndoItemWidget(QWidget* parent = nullptr);

    void reload(VInfo_ptr) override;
    QWidget* realWidget() override;
    void clearContents() override;

    void infoReady(VReply*) override;
    void infoFailed(VReply*) override;
    void infoProgress(VReply*) override;
    void infoAppended(VReply*) override;

    void taskChanged(VTask_ptr) override;

    void nodeChanged(const VNode*, const std::vector<ecf::Aspect::Type>&) override;
    void defsChanged(const std::vector<ecf::Aspect::Type>&) override;

private Q_SLOTS:
    void onReloadClicked(bool);
    void onShowAllToggled(bool);
    void onCopyRevertTriggered();
    void onRunUndoTriggered();
    void onShowDetailsTriggered();
    void onCopyRowTriggered();
    void onSelectionChanged();

private:
    enum Column {
        IndicatorColumn = 0,
        IdColumn,
        TimestampColumn,
        UserColumn,
        NodePathColumn,
        ActionColumn,
        ForwardColumn,
        RevertColumn,
        StatusColumn,
        ColumnCount
    };

    enum DataRole {
        IdRole = Qt::UserRole + 1,
        RawLineRole,
        StatusMessageRole,
        RevertCommandRole,
        ForwardCommandRole,
        StatusRole,
        ActionNameRole,
        NodePathRole,
        TargetNameRole,
        TimestampRole,
        EntryUserRole
    };

    void updateState(const ChangeFlags&) override;
    void updateSummaryLabel(const std::vector<ecf::UndoTextEntry>& records);
    void updateActionState();
    void resetData();
    bool selectedEntry(ecf::UndoTextEntry& out) const;
    void showDetailsForItem(QTreeWidgetItem* item);
    void toClipboard(const QString& txt) const;

    UndoProvider* undoProvider_{nullptr};
    VTask_ptr applyTask_;

    QLabel* summaryLabel_{nullptr};
    QToolButton* showAllTb_{nullptr};
    QToolButton* reloadTb_{nullptr};
    QTreeWidget* tree_{nullptr};

    QAction* actionCopyRevert_{nullptr};
    QAction* actionRunUndo_{nullptr};
    QAction* actionShowDetails_{nullptr};
    QAction* actionCopyRow_{nullptr};
};

#endif
