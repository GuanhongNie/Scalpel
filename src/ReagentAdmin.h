#pragma once

#include <QDialog>

namespace Ui {
class ReagentAdmin;
}

class ReagentAdmin : public QDialog
{
    Q_OBJECT

public:
    explicit ReagentAdmin(QWidget *parent = nullptr);
    ~ReagentAdmin() override;

private:
    void initializeComboBoxes();
    void updateStainingTabs();

    Ui::ReagentAdmin *ui;
};
