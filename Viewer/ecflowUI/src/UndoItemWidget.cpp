/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "UndoItemWidget.hpp"

#include <QAction>
#include <QClipboard>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QStyle>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    #include <QGuiApplication>
#else
    #include <QApplication>
#endif

#include "InfoProvider.hpp"
#include "VReply.hpp"

namespace {

QString fromStd(const std::string& s) {
    return QString::fromStdString(s);
}

}

UndoItemWidget::UndoItemWidget(QWidget* parent)
    : QWidget(parent) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(1);

    auto* topLayout = new QHBoxLayout();
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(1);

    summaryLabel_ = new QLabel(this);
    summaryLabel_->setText("No undo data");
    topLayout->addWidget(summaryLabel_);
    topLayout->addStretch(1);

    showAllTb_ = new QToolButton(this);
    showAllTb_->setAutoRaise(true);
    showAllTb_->setCheckable(true);
    showAllTb_->setChecked(true);
    showAllTb_->setText("All");
    showAllTb_->setToolTip("Toggle between all records and only available records");
    connect(showAllTb_, SIGNAL(toggled(bool)), this, SLOT(onShowAllToggled(bool)));
    topLayout->addWidget(showAllTb_);

    reloadTb_ = new QToolButton(this);
    reloadTb_->setAutoRaise(true);
    reloadTb_->setIcon(QPixmap(":/viewer/sync.svg"));
    reloadTb_->setToolTip("Reload undo records");
    connect(reloadTb_, SIGNAL(clicked(bool)), this, SLOT(onReloadClicked(bool)));
    topLayout->addWidget(reloadTb_);

    mainLayout->addLayout(topLayout);

    tree_ = new QTreeWidget(this);
    tree_->setRootIsDecorated(false);
    tree_->setUniformRowHeights(true);
    tree_->setAllColumnsShowFocus(true);
    tree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree_->setAlternatingRowColors(true);
    tree_->setContextMenuPolicy(Qt::ActionsContextMenu);
    tree_->setColumnCount(ColumnCount);
    QStringList labels;
    labels << "Undo" << "Id" << "Timestamp" << "User" << "Node path" << "Action" << "Forward command"
           << "Revert command" << "Status";
    tree_->setHeaderLabels(labels);
    tree_->header()->setStretchLastSection(false);
#if QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    tree_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
#endif
    connect(tree_, SIGNAL(itemSelectionChanged()), this, SLOT(onSelectionChanged()));
    mainLayout->addWidget(tree_);

    actionCopyRevert_ = new QAction("Copy revert command", this);
    connect(actionCopyRevert_, SIGNAL(triggered()), this, SLOT(onCopyRevertTriggered()));
    tree_->addAction(actionCopyRevert_);

    actionRunUndo_ = new QAction("Run undo/revert", this);
    connect(actionRunUndo_, SIGNAL(triggered()), this, SLOT(onRunUndoTriggered()));
    tree_->addAction(actionRunUndo_);

    actionShowDetails_ = new QAction("Show details", this);
    connect(actionShowDetails_, SIGNAL(triggered()), this, SLOT(onShowDetailsTriggered()));
    tree_->addAction(actionShowDetails_);

    actionCopyRow_ = new QAction("Copy raw record", this);
    connect(actionCopyRow_, SIGNAL(triggered()), this, SLOT(onCopyRowTriggered()));
    tree_->addAction(actionCopyRow_);

    undoProvider_ = new UndoProvider(this);
    undoProvider_->setStatusFilter("all");

    updateActionState();
}

QWidget* UndoItemWidget::realWidget() {
    return this;
}

void UndoItemWidget::reload(VInfo_ptr info) {
    assert(active_);

    if (suspended_) {
        return;
    }

    resetData();

    if (info && info->server() && info->server()->isDisabled()) {
        setEnabled(false);
        return;
    }

    setEnabled(true);
    info_ = info;

    if (info_) {
        undoProvider_->setStatusFilter(showAllTb_->isChecked() ? "all" : "available");
        summaryLabel_->setText("Loading undo records...");
        undoProvider_->info(info_);
    }
}

void UndoItemWidget::clearContents() {
    InfoPanelItem::clear();
    resetData();
}

void UndoItemWidget::resetData() {
    tree_->clear();
    summaryLabel_->setText("No undo data");
    updateActionState();
}

void UndoItemWidget::infoReady(VReply* reply) {
    tree_->clear();

    std::vector<ecf::UndoTextEntry> records;
    records.reserve(reply->textVec().size());

    for (const auto& line : reply->textVec()) {
        ecf::UndoTextEntry entry;
        if (!ecf::parse_undo_text_line(line, entry)) {
            continue;
        }

        records.push_back(entry);

        auto* item = new QTreeWidgetItem(tree_);

        const bool available = ecf::undo_status_available(entry.status);
        item->setText(IndicatorColumn, available ? "available" : "blocked");
        item->setIcon(IndicatorColumn,
                      style()->standardIcon(available ? QStyle::SP_DialogApplyButton : QStyle::SP_MessageBoxWarning));

        item->setText(IdColumn, QString::number(entry.id));
        item->setText(TimestampColumn, fromStd(entry.timestamp_utc));
        item->setText(UserColumn, fromStd(entry.user));
        item->setText(NodePathColumn, fromStd(entry.node_path));
        item->setText(ActionColumn, fromStd(entry.action));
        item->setText(ForwardColumn, fromStd(entry.forward_cmd));
        item->setText(RevertColumn, fromStd(entry.revert_cmd));

        QString statusTxt = fromStd(entry.status);
        if (!entry.status_message.empty()) {
            statusTxt += " (" + fromStd(entry.status_message) + ")";
        }
        item->setText(StatusColumn, statusTxt);

        item->setData(IndicatorColumn, IdRole, QVariant::fromValue<qulonglong>(entry.id));
        item->setData(IndicatorColumn, RawLineRole, fromStd(entry.raw_line));
        item->setData(IndicatorColumn, StatusMessageRole, fromStd(entry.status_message));
        item->setData(IndicatorColumn, RevertCommandRole, fromStd(entry.revert_cmd));
        item->setData(IndicatorColumn, ForwardCommandRole, fromStd(entry.forward_cmd));
        item->setData(IndicatorColumn, StatusRole, fromStd(entry.status));
        item->setData(IndicatorColumn, ActionNameRole, fromStd(entry.action));
        item->setData(IndicatorColumn, NodePathRole, fromStd(entry.node_path));
        item->setData(IndicatorColumn, TargetNameRole, fromStd(entry.target_name));
        item->setData(IndicatorColumn, TimestampRole, fromStd(entry.timestamp_utc));
        item->setData(IndicatorColumn, EntryUserRole, fromStd(entry.user));
        item->setToolTip(IndicatorColumn, available ? "Undo available" : "Undo blocked");
    }

    tree_->sortItems(IdColumn, Qt::DescendingOrder);
    updateSummaryLabel(records);
    updateActionState();
}

void UndoItemWidget::infoFailed(VReply* reply) {
    const std::string err = reply ? reply->errorText(" ") : std::string();
    if (!err.empty()) {
        summaryLabel_->setText(QString("Undo list unavailable: ") + fromStd(err));
    }
    else {
        summaryLabel_->setText("Undo list unavailable");
    }
    updateActionState();
}

void UndoItemWidget::infoProgress(VReply*) {
}

void UndoItemWidget::infoAppended(VReply*) {
}

void UndoItemWidget::taskChanged(VTask_ptr task) {
    if (!applyTask_ || task != applyTask_) {
        return;
    }

    switch (task->status()) {
        case VTask::FINISHED: {
            applyTask_.reset();
            if (info_) {
                undoProvider_->info(info_);
            }
            break;
        }
        case VTask::ABORTED:
        case VTask::REJECTED:
        case VTask::CANCELLED: {
            QString msg = "Undo command failed";
            if (task->reply()) {
                const std::string err = task->reply()->errorText("\n");
                if (!err.empty()) {
                    msg += "\n\n" + fromStd(err);
                }
            }
            QMessageBox::warning(this, "Undo", msg);
            applyTask_.reset();
            break;
        }
        default:
            break;
    }
}

void UndoItemWidget::nodeChanged(const VNode*, const std::vector<ecf::Aspect::Type>&) {
}

void UndoItemWidget::defsChanged(const std::vector<ecf::Aspect::Type>&) {
}

void UndoItemWidget::onReloadClicked(bool) {
    if (info_) {
        undoProvider_->setStatusFilter(showAllTb_->isChecked() ? "all" : "available");
        undoProvider_->info(info_);
    }
}

void UndoItemWidget::onShowAllToggled(bool) {
    if (info_) {
        undoProvider_->setStatusFilter(showAllTb_->isChecked() ? "all" : "available");
        undoProvider_->info(info_);
    }
}

void UndoItemWidget::onCopyRevertTriggered() {
    QString txt;
    const auto items = tree_->selectedItems();
    for (int i = 0; i < items.count(); i++) {
        const QString cmd = items.at(i)->data(IndicatorColumn, RevertCommandRole).toString();
        if (!cmd.isEmpty()) {
            if (!txt.isEmpty()) {
                txt += "\n";
            }
            txt += cmd;
        }
    }
    toClipboard(txt);
}

void UndoItemWidget::onRunUndoTriggered() {
    if (applyTask_ || !info_ || !info_->server()) {
        return;
    }

    ecf::UndoTextEntry entry;
    if (!selectedEntry(entry)) {
        return;
    }

    if (!ecf::undo_status_available(entry.status)) {
        QMessageBox::information(this, "Undo", "Selected record cannot be undone in its current state.");
        return;
    }

    applyTask_ = VTask::create(VTask::CommandTask, this);
    applyTask_->commandAsStr(ecf::build_undo_apply_command(entry.id));
    info_->server()->run(applyTask_);
    updateActionState();
}

void UndoItemWidget::onShowDetailsTriggered() {
    const auto items = tree_->selectedItems();
    if (items.isEmpty()) {
        return;
    }
    showDetailsForItem(items.front());
}

void UndoItemWidget::onCopyRowTriggered() {
    QString txt;
    const auto items = tree_->selectedItems();
    for (int i = 0; i < items.count(); i++) {
        const QString line = items.at(i)->data(IndicatorColumn, RawLineRole).toString();
        if (!line.isEmpty()) {
            if (!txt.isEmpty()) {
                txt += "\n";
            }
            txt += line;
        }
    }
    toClipboard(txt);
}

void UndoItemWidget::onSelectionChanged() {
    updateActionState();
}

void UndoItemWidget::updateState(const ChangeFlags& flags) {
    if (flags.isSet(SelectedChanged) && !selected_) {
        reloadTb_->setEnabled(false);
        return;
    }

    if (flags.isSet(SuspendedChanged) && suspended_) {
        reloadTb_->setEnabled(false);
        return;
    }

    reloadTb_->setEnabled(true);
    updateActionState();
}

void UndoItemWidget::updateSummaryLabel(const std::vector<ecf::UndoTextEntry>& records) {
    int available_num = 0;
    int blocked_num   = 0;
    for (const auto& r : records) {
        if (ecf::undo_status_available(r.status)) {
            available_num++;
        }
        else if (ecf::undo_status_blocked(r.status)) {
            blocked_num++;
        }
    }

    summaryLabel_->setText(QString("Undo records: %1 (available: %2, blocked: %3)")
                               .arg(static_cast<int>(records.size()))
                               .arg(available_num)
                               .arg(blocked_num));
}

void UndoItemWidget::updateActionState() {
    const auto selected = tree_->selectedItems();
    const bool hasSel   = !selected.isEmpty();
    actionCopyRow_->setEnabled(hasSel);
    actionShowDetails_->setEnabled(hasSel);
    actionCopyRevert_->setEnabled(hasSel);

    bool canRun = false;
    if (selected.size() == 1 && !applyTask_) {
        canRun = ecf::undo_status_available(selected.front()->data(IndicatorColumn, StatusRole).toString().toStdString());
    }
    actionRunUndo_->setEnabled(canRun);
}

bool UndoItemWidget::selectedEntry(ecf::UndoTextEntry& out) const {
    const auto items = tree_->selectedItems();
    if (items.size() != 1) {
        return false;
    }

    QTreeWidgetItem* item = items.front();
    out.id             = item->data(IndicatorColumn, IdRole).toULongLong();
    out.raw_line       = item->data(IndicatorColumn, RawLineRole).toString().toStdString();
    out.status_message = item->data(IndicatorColumn, StatusMessageRole).toString().toStdString();
    out.revert_cmd     = item->data(IndicatorColumn, RevertCommandRole).toString().toStdString();
    out.forward_cmd    = item->data(IndicatorColumn, ForwardCommandRole).toString().toStdString();
    out.status         = item->data(IndicatorColumn, StatusRole).toString().toStdString();
    out.action         = item->data(IndicatorColumn, ActionNameRole).toString().toStdString();
    out.node_path      = item->data(IndicatorColumn, NodePathRole).toString().toStdString();
    out.target_name    = item->data(IndicatorColumn, TargetNameRole).toString().toStdString();
    out.timestamp_utc  = item->data(IndicatorColumn, TimestampRole).toString().toStdString();
    out.user           = item->data(IndicatorColumn, EntryUserRole).toString().toStdString();
    return true;
}

void UndoItemWidget::showDetailsForItem(QTreeWidgetItem* item) {
    if (!item) {
        return;
    }

    QString txt;
    txt += "id: " + item->text(IdColumn) + "\n";
    txt += "timestamp: " + item->data(IndicatorColumn, TimestampRole).toString() + "\n";
    txt += "user: " + item->data(IndicatorColumn, EntryUserRole).toString() + "\n";
    txt += "node: " + item->data(IndicatorColumn, NodePathRole).toString() + "\n";
    txt += "target: " + item->data(IndicatorColumn, TargetNameRole).toString() + "\n";
    txt += "action: " + item->data(IndicatorColumn, ActionNameRole).toString() + "\n";
    txt += "status: " + item->data(IndicatorColumn, StatusRole).toString() + "\n";

    const QString statusMsg = item->data(IndicatorColumn, StatusMessageRole).toString();
    if (!statusMsg.isEmpty()) {
        txt += "status detail: " + statusMsg + "\n";
    }

    txt += "\nforward command:\n" + item->data(IndicatorColumn, ForwardCommandRole).toString() + "\n";
    txt += "\nrevert command:\n" + item->data(IndicatorColumn, RevertCommandRole).toString() + "\n";
    txt += "\nraw payload:\n" + item->data(IndicatorColumn, RawLineRole).toString();

    QMessageBox::information(this, "Undo details", txt);
}

void UndoItemWidget::toClipboard(const QString& txt) const {
#if QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    QClipboard* cb = QGuiApplication::clipboard();
    cb->setText(txt, QClipboard::Clipboard);
    cb->setText(txt, QClipboard::Selection);
#else
    QClipboard* cb = QApplication::clipboard();
    cb->setText(txt, QClipboard::Clipboard);
    cb->setText(txt, QClipboard::Selection);
#endif
}

static InfoPanelItemMaker<UndoItemWidget> maker1("undo");
