#include "service_book.h"

#include <QApplication>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QKeyEvent>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QValidator>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <limits>
#include <sstream>
#include <vector>

namespace
{
QString text(const std::string& value)
{
    return QString::fromStdString(value);
}

QLabel* label(const QString& value, const QString& style = {})
{
    QLabel* result = new QLabel(value);
    result->setObjectName(style);
    result->setTextFormat(Qt::PlainText);
    return result;
}

class PlateValidator : public QValidator
{
public:
    PlateValidator(QObject* parent) : QValidator(parent)
    {
    }

    State validate(QString& input, int&) const override
    {
        int digitCount = 0;
        int letterCount = 0;
        const QString allowedLetters = QStringLiteral("АВЕКМНОРСТУХ");
        for (int i = 0; i < input.size(); i++)
        {
            QChar ch = input[i].toUpper();
            if (ch >= '0' && ch <= '9')
            {
                digitCount++;
            }
            else if (allowedLetters.contains(ch))
            {
                letterCount++;
            }
            else
            {
                return Invalid;
            }
        }
        if (digitCount > 3 || letterCount > 3)
        {
            return Invalid;
        }
        input = input.toUpper();
        if (digitCount == 3 && letterCount == 3)
        {
            return Acceptable;
        }
        return Intermediate;
    }
};

bool validDate(const QString& dateText)
{
    const QString format = "dd.MM.yyyy";
    QDate date = QDate::fromString(dateText, format);
    return date.isValid() && date.toString(format) == dateText;
}

class DateField : public QLineEdit
{
public:
    DateField(QWidget* parent = nullptr) : QLineEdit(parent)
    {
        setPlaceholderText("ДД.ММ.ГГГГ");
        connect(this, &QLineEdit::textEdited, this, &DateField::formatDate);
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        int position = cursorPosition();
        if (!hasSelectedText())
        {
            if (event->key() == Qt::Key_Backspace && position > 0 && text()[position - 1] == '.')
            {
                setCursorPosition(position - 1);
            }
            else if (event->key() == Qt::Key_Delete && position < text().size() && text()[position] == '.')
            {
                setCursorPosition(position + 1);
            }
        }
        QLineEdit::keyPressEvent(event);
    }

private:
    void formatDate()
    {
        QString digits;
        int digitsBeforeCursor = 0;
        int oldCursorPosition = cursorPosition();
        QString input = text();
        for (int i = 0; i < input.size(); i++)
        {
            if (input[i] >= '0' && input[i] <= '9' && digits.size() < 8)
            {
                digits += input[i];
                if (i < oldCursorPosition)
                {
                    digitsBeforeCursor++;
                }
            }
        }

        QString formattedDate = digits;
        if (digits.size() >= 2)
        {
            formattedDate.insert(2, '.');
        }
        if (digits.size() >= 4)
        {
            formattedDate.insert(5, '.');
        }
        int position = digitsBeforeCursor;
        if (digitsBeforeCursor >= 2)
        {
            position++;
        }
        if (digitsBeforeCursor >= 4)
        {
            position++;
        }
        setText(formattedDate);
        setCursorPosition(position);
    }
};

class Form : public QDialog
{
public:
    Form(const QString& title, QWidget* parent) : QDialog(parent)
    {
        setWindowTitle(title);
        setMinimumWidth(440);
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 22, 22, 22);
        layout->setSpacing(16);
        layout->addWidget(label(title, "section"));
        QWidget* fields = new QWidget;
        fields_ = new QFormLayout(fields);
        fields_->setContentsMargins(0, 0, 0, 0);
        fields_->setHorizontalSpacing(16);
        fields_->setVerticalSpacing(10);
        fields_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        layout->addWidget(fields);

        QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
        buttons->button(QDialogButtonBox::Save)->setObjectName("primary");
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        connect(buttons, &QDialogButtonBox::accepted, this, &Form::save);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
    }

    QLineEdit* addText(const QString& title)
    {
        QLineEdit* field = new QLineEdit;
        addField(title, field);
        requiredText_.push_back(field);
        return field;
    }

    QLineEdit* addDate(const QString& title)
    {
        date_ = new DateField;
        addField(title, date_);
        return date_;
    }

    void addField(const QString& title, QWidget* field)
    {
        fields_->addRow(title, field);
        field->setAccessibleName(title);
    }

    void save()
    {
        for (int i = 0; i < (int)requiredText_.size(); i++)
        {
            QLineEdit* field = requiredText_[i];
            if (field->isEnabled() && field->text().trimmed().isEmpty())
            {
                QMessageBox::warning(this, "Проверьте ввод", "Заполните поле «" +
                                     field->accessibleName() + "».");
                field->setFocus();
                return;
            }
        }
        if (date_ != nullptr && !validDate(date_->text()))
        {
            QMessageBox::warning(this, "Неверная дата",
                "Введите существующую дату в формате ДД.ММ.ГГГГ, например 20.12.2012.");
            date_->setFocus();
            date_->selectAll();
            return;
        }
        accept();
    }

private:
    QFormLayout* fields_;
    std::vector<QLineEdit*> requiredText_;
    QLineEdit* date_ = nullptr;
};

class WorkForm : public Form
{
public:
    WorkForm(const Car& car, int selectedRow, QWidget* parent)
        : Form("Записать работу", parent), car_(car)
    {
        plans = new QComboBox;
        plans->addItem("Внеплановая работа", -1);
        for (int i = 0; i < car.serviceCount(); ++i)
        {
            const Service& service = car.service(i);
            if (service.isPlanned())
            {
                plans->addItem(text(service.work()) + " · " + text(service.plannedDate()), i);
                if (i == selectedRow)
                {
                    plans->setCurrentIndex(plans->count() - 1);
                }
            }
        }
        addField("План ТО", plans);
        work = addText("Работа");
        date = addDate("Дата выполнения");
        mileage = new QSpinBox;
        mileage->setRange(0, std::numeric_limits<int>::max());
        mileage->setSuffix(" км");
        addField("Пробег", mileage);
        materials = addText("Расходники");
        materials->setPlaceholderText("Например: масло 4 л, фильтр 1 шт.");

        connect(plans, &QComboBox::currentIndexChanged, this, &WorkForm::updateWork);
        updateWork();
    }

    QComboBox* plans;
    QLineEdit* work;
    QLineEdit* date;
    QSpinBox* mileage;
    QLineEdit* materials;

private:
    void updateWork()
    {
        int planIndex = plans->currentData().toInt();
        work->setEnabled(planIndex == -1);
        if (planIndex >= 0)
        {
            work->setText(text(car_.service(planIndex).work()));
        }
        else
        {
            work->clear();
        }
    }

    const Car& car_;
};

class AutoServiceWindow : public QWidget
{
public:
    explicit AutoServiceWindow(ServiceBook& book) : book_(book)
    {
        setWindowTitle("Запиши Свое ТО!");
        setMinimumSize(780, 520);
        resize(970, 620);

        QVBoxLayout* page = new QVBoxLayout(this);
        page->setContentsMargins(28, 22, 28, 20);
        page->setSpacing(18);
        page->addWidget(label("Запиши Свое ТО!", "title"));

        QHBoxLayout* panels = new QHBoxLayout;
        panels->setSpacing(16);
        page->addLayout(panels, 1);

        QWidget* sidebar = new QWidget;
        sidebar->setObjectName("panel");
        sidebar->setFixedWidth(230);
        QVBoxLayout* left = new QVBoxLayout(sidebar);
        left->setContentsMargins(14, 14, 14, 14);
        left->setSpacing(12);
        left->addWidget(label("Автомобили", "section"));
        cars_ = new QListWidget;
        cars_->setAccessibleName("Автомобили");
        cars_->setTextElideMode(Qt::ElideRight);
        left->addWidget(cars_, 1);
        QPushButton* addCar = new QPushButton("Добавить автомобиль");
        addCar->setObjectName("primary");
        left->addWidget(addCar);
        panels->addWidget(sidebar);

        QWidget* card = new QWidget;
        card->setObjectName("panel");
        QVBoxLayout* right = new QVBoxLayout(card);
        right->setContentsMargins(20, 16, 20, 16);
        right->setSpacing(12);
        carTitle_ = label({}, "section");
        carTitle_->setWordWrap(true);
        owner_ = label({}, "muted");
        owner_->setWordWrap(true);
        right->addWidget(carTitle_);
        right->addWidget(owner_);

        QHBoxLayout* actions = new QHBoxLayout;
        plan_ = new QPushButton("Запланировать ТО");
        record_ = new QPushButton("Записать работу");
        record_->setObjectName("primary");
        actions->addWidget(plan_);
        actions->addWidget(record_);
        actions->addStretch();
        right->addLayout(actions);

        history_ = new QTableWidget(0, 3);
        history_->setAccessibleName("История обслуживания");
        history_->setHorizontalHeaderLabels({"Работа", "Статус", "Плановая дата"});
        history_->verticalHeader()->hide();
        history_->verticalHeader()->setDefaultSectionSize(34);
        history_->horizontalHeader()->setStretchLastSection(false);
        history_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        history_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        history_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        history_->setSelectionBehavior(QAbstractItemView::SelectRows);
        history_->setSelectionMode(QAbstractItemView::SingleSelection);
        history_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        history_->setShowGrid(false);
        history_->setAlternatingRowColors(true);
        right->addWidget(history_, 1);

        details_ = label({}, "details");
        details_->setWordWrap(true);
        details_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        right->addWidget(details_);
        panels->addWidget(card, 1);

        connect(addCar, &QPushButton::clicked, this, &AutoServiceWindow::addCar);
        connect(plan_, &QPushButton::clicked, this, &AutoServiceWindow::planService);
        connect(record_, &QPushButton::clicked, this, &AutoServiceWindow::recordWork);
        connect(cars_, &QListWidget::currentRowChanged, this, &AutoServiceWindow::showCar);
        connect(history_, &QTableWidget::itemSelectionChanged, this, &AutoServiceWindow::showDetails);

        for (int i = 0; i < book_.carCount(); ++i)
        {
            addCarToList(book_.getCar(i));
        }
        cars_->setCurrentRow(0);
        showCar();
    }

private:
    void addCarToList(const Car& car)
    {
        QListWidgetItem* item = new QListWidgetItem(text(car.plate()) + "   " + text(car.model()), cars_);
        item->setToolTip(text(car.model()) + " · " + text(car.owner()));
    }

    void showCar()
    {
        int carIndex = cars_->currentRow();
        plan_->setEnabled(carIndex >= 0);
        record_->setEnabled(carIndex >= 0);
        history_->setRowCount(0);

        if (carIndex < 0)
        {
            carTitle_->setText("Добавьте автомобиль");
            owner_->clear();
            details_->setText("Здесь появятся плановые и выполненные работы.");
            return;
        }

        const Car& car = book_.getCar(carIndex);
        carTitle_->setText(text(car.model()) + "  ·  " + text(car.plate()));
        owner_->setText("Владелец: " + text(car.owner()));
        history_->setRowCount(car.serviceCount());
        for (int i = 0; i < car.serviceCount(); ++i)
        {
            const Service& service = car.service(i);
            history_->setItem(i, 0, new QTableWidgetItem(text(service.work())));
            QString status = "Выполнено";
            if (service.isPlanned())
            {
                status = "План";
            }
            history_->setItem(i, 1, new QTableWidgetItem(status));
            QString date = text(service.plannedDate());
            if (date.isEmpty())
            {
                date = "—";
            }
            history_->setItem(i, 2, new QTableWidgetItem(date));
        }
        if (car.serviceCount() > 0)
        {
            history_->selectRow(car.serviceCount() - 1);
        }
        showDetails();
    }

    void showDetails()
    {
        int carIndex = cars_->currentRow();
        int serviceIndex = history_->currentRow();
        if (carIndex < 0 || serviceIndex < 0)
        {
            details_->setText("Записей об обслуживании пока нет.");
            return;
        }
        std::ostringstream output;
        book_.getCar(carIndex).service(serviceIndex).print(output);
        details_->setText(text(output.str()).trimmed());
    }

    bool save()
    {
        if (book_.save())
        {
            return true;
        }

        QMessageBox::warning(this, "Ошибка записи", "Не удалось сохранить журнал service.txt.");
        if (book_.load())
        {
            showCar();
        }
        else
        {
            close();
        }
        return false;
    }

    void addCar()
    {
        Form form("Добавить автомобиль", this);
        QLineEdit* plate = form.addText("Госномер");
        plate->setPlaceholderText("Е666КХ");
        plate->setMaxLength(6);
        plate->setValidator(new PlateValidator(plate));
        QLineEdit* model = form.addText("Марка и модель");
        QLineEdit* owner = form.addText("Владелец");

        while (form.exec() == QDialog::Accepted)
        {
            QString number = plate->text();
            if (!plate->hasAcceptableInput())
            {
                QMessageBox::warning(this, "Неверный госномер",
                    "Номер должен содержать ровно 3 цифры и 3 буквы из набора АВЕКМНОРСТУХ, например Е666КХ. "
                    "Пробелы и другие символы недопустимы.");
                plate->selectAll();
                plate->setFocus();
                continue;
            }
            if (!book_.addCar(number.toStdString(),
                              model->text().trimmed().toStdString(),
                              owner->text().trimmed().toStdString()))
            {
                QMessageBox::warning(this, "Госномер занят", "Автомобиль с таким госномером уже есть.");
                plate->selectAll();
                plate->setFocus();
                continue;
            }
            if (save())
            {
                int newCarIndex = book_.carCount() - 1;
                addCarToList(book_.getCar(newCarIndex));
                cars_->setCurrentRow(newCarIndex);
            }
            return;
        }
    }

    void planService()
    {
        int carIndex = cars_->currentRow();
        Form form("Запланировать ТО", this);
        QLineEdit* work = form.addText("Работа");
        QLineEdit* date = form.addDate("Плановая дата");
        if (form.exec() == QDialog::Accepted)
        {
            book_.planService(carIndex, work->text().trimmed().toStdString(),
                              date->text().toStdString());
            if (save())
            {
                showCar();
            }
        }
    }

    void recordWork()
    {
        int carIndex = cars_->currentRow();
        const Car& car = book_.getCar(carIndex);
        WorkForm form(car, history_->currentRow(), this);

        if (form.exec() != QDialog::Accepted)
        {
            return;
        }
        int planIndex = form.plans->currentData().toInt();
        std::string doneDate = form.date->text().toStdString();
        std::string supplies = form.materials->text().trimmed().toStdString();
        if (planIndex == -1)
        {
            book_.recordWork(carIndex, form.work->text().trimmed().toStdString(), doneDate,
                             form.mileage->value(), supplies);
        }
        else
        {
            book_.finishService(carIndex, planIndex, doneDate, form.mileage->value(), supplies);
        }

        if (save())
        {
            showCar();
            if (planIndex >= 0)
            {
                history_->selectRow(planIndex);
            }
        }
    }

    ServiceBook& book_;
    QListWidget* cars_;
    QLabel* carTitle_;
    QLabel* owner_;
    QTableWidget* history_;
    QLabel* details_;
    QPushButton* plan_;
    QPushButton* record_;
};
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QFile style(":/autoservice.qss");
    if (style.open(QIODevice::ReadOnly))
    {
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
    }

    QDir journalFolder(QApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    if (journalFolder.dirName() == "MacOS")
    {
        journalFolder.cdUp();
        journalFolder.cdUp();
        journalFolder.cdUp();
    }
#endif
    if (app.arguments().size() > 1)
    {
        journalFolder = QDir(app.arguments().at(1));
    }
    if (!QDir::setCurrent(journalFolder.absolutePath()))
    {
        QMessageBox::critical(nullptr, "Ошибка", "Не удалось открыть папку журнала.");
        return 1;
    }
    ServiceBook book;
    if (!book.load())
    {
        QMessageBox::critical(nullptr, "Ошибка", "Не удалось прочитать журнал:\n" +
                              journalFolder.absoluteFilePath("service.txt"));
        return 1;
    }

    AutoServiceWindow window(book);
    window.show();
    return app.exec();
}
