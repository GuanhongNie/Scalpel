#pragma once

#include <QWidget>

namespace Ui {
class ReagentManager;
}

class ReagentManager : public QWidget
{
    Q_OBJECT

public:
    explicit ReagentManager(QWidget *parent = nullptr);
    ~ReagentManager() override;

private:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void onAddReagent();
    void updateTableColumns();
    void updateTableRows();

    Ui::ReagentManager *ui;
};
