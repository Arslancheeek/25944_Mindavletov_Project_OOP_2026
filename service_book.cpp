#include "service_book.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace
{
const char dataFile[] = "service.txt";
const char tempFile[] = "service.tmp";

bool readLine(std::istream& input, std::string& line)
{
    if (!std::getline(input, line))
    {
        return false;
    }
    if (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }
    return true;
}
}

Service::Service(const std::string& work, const std::string& plannedDate)
    : work_(work), plannedDate_(plannedDate)
{
}

const std::string& Service::work() const
{
    return work_;
}

const std::string& Service::plannedDate() const
{
    return plannedDate_;
}

void Service::saveStart(std::ostream& out) const
{
    out << "SERVICE\n" << work_ << '\n' << plannedDate_ << '\n';
}

PlannedService::PlannedService(const std::string& work, const std::string& plannedDate)
    : Service(work, plannedDate)
{
}

bool PlannedService::isPlanned() const
{
    return true;
}

void PlannedService::print(std::ostream& out) const
{
    out << "План: " << plannedDate() << " | " << work() << '\n';
}

void PlannedService::save(std::ostream& out) const
{
    saveStart(out);
    out << "\n0\n\n";
}

CompletedService::CompletedService(const std::string& work, const std::string& plannedDate,
                                   const std::string& date, int mileage,
                                   const std::string& materials)
    : Service(work, plannedDate), date_(date), mileage_(mileage), materials_(materials)
{
}

bool CompletedService::isPlanned() const
{
    return false;
}

void CompletedService::print(std::ostream& out) const
{
    out << "Выполнено: " << date_ << " | " << work() << " | " << mileage_
        << " км | Расходники: " << materials_;
    if (!plannedDate().empty())
    {
        out << " | Плановая дата: " << plannedDate();
    }
    out << '\n';
}

void CompletedService::save(std::ostream& out) const
{
    saveStart(out);
    out << date_ << '\n' << mileage_ << '\n' << materials_ << '\n';
}

Car::Car(const std::string& plate, const std::string& model, const std::string& owner)
    : plate_(plate), model_(model), owner_(owner)
{
}

const std::string& Car::plate() const
{
    return plate_;
}

const std::string& Car::model() const
{
    return model_;
}

const std::string& Car::owner() const
{
    return owner_;
}

int Car::serviceCount() const
{
    return static_cast<int>(services_.size());
}

const Service& Car::service(int index) const
{
    return *services_.at(index);
}

void Car::print(std::ostream& out) const
{
    out << plate_ << " | " << model_ << " | Владелец: " << owner_ << '\n';
    if (services_.empty())
    {
        out << "Записей об обслуживании пока нет.\n";
    }
    for (int i = 0; i < serviceCount(); i++)
    {
        services_[i]->print(out);
    }
}

int ServiceBook::carCount() const
{
    return static_cast<int>(cars_.size());
}

int ServiceBook::findCar(const std::string& plate) const
{
    for (int i = 0; i < carCount(); ++i)
    {
        if (cars_[i].plate() == plate)
        {
            return i;
        }
    }
    return -1;
}

const Car& ServiceBook::getCar(int index) const
{
    return cars_.at(index);
}

bool ServiceBook::addCar(const std::string& plate, const std::string& model,
                         const std::string& owner)
{
    if (findCar(plate) != -1)
    {
        return false;
    }
    cars_.push_back(Car(plate, model, owner));
    return true;
}

void ServiceBook::planService(int carIndex, const std::string& work, const std::string& date)
{
    cars_.at(carIndex).services_.push_back(std::make_unique<PlannedService>(work, date));
}

void ServiceBook::recordWork(int carIndex, const std::string& work, const std::string& date,
                             int mileage, const std::string& materials)
{
    cars_.at(carIndex).services_.push_back(
        std::make_unique<CompletedService>(work, "", date, mileage, materials));
}

void ServiceBook::finishService(int carIndex, int serviceIndex, const std::string& date,
                                int mileage, const std::string& materials)
{
    Car& car = cars_.at(carIndex);
    const Service& service = car.service(serviceIndex);
    if (service.isPlanned())
    {
        car.services_[serviceIndex] = std::make_unique<CompletedService>(
            service.work(), service.plannedDate(), date, mileage, materials);
    }
}

bool ServiceBook::load()
{
    std::ofstream createFile(dataFile, std::ios::app);
    createFile.close();
    std::ifstream file(dataFile);
    if (!file)
    {
        return false;
    }

    ServiceBook loaded;
    std::string type;
    while (readLine(file, type))
    {
        if (type == "CAR")
        {
            std::string plate, model, owner;
            if (!readLine(file, plate) || !readLine(file, model) || !readLine(file, owner)
                || !loaded.addCar(plate, model, owner))
            {
                return false;
            }
        }
        else if (type == "SERVICE" && !loaded.cars_.empty())
        {
            std::string work, plannedDate, doneDate, mileageLine, materials;
            if (!readLine(file, work) || !readLine(file, plannedDate)
                || !readLine(file, doneDate) || !readLine(file, mileageLine)
                || !readLine(file, materials))
            {
                return false;
            }

            std::istringstream mileageInput(mileageLine);
            int mileage;
            char extra;
            if (!(mileageInput >> mileage) || mileage < 0 || (mileageInput >> extra))
            {
                return false;
            }

            int carIndex = loaded.carCount() - 1;
            if (doneDate.empty())
            {
                loaded.planService(carIndex, work, plannedDate);
            }
            else
            {
                loaded.cars_[carIndex].services_.push_back(
                    std::make_unique<CompletedService>(work, plannedDate, doneDate, mileage, materials));
            }
        }
        else
        {
            return false;
        }
    }

    if (!file.eof() || file.bad())
    {
        return false;
    }
    cars_.swap(loaded.cars_);
    return true;
}

bool ServiceBook::save() const
{
    std::ofstream file(tempFile);
    if (!file)
    {
        return false;
    }
    for (int i = 0; i < carCount(); i++)
    {
        const Car& car = cars_[i];
        file << "CAR\n" << car.plate_ << '\n' << car.model_ << '\n' << car.owner_ << '\n';
        for (int j = 0; j < car.serviceCount(); j++)
        {
            car.service(j).save(file);
        }
    }
    file.close();
    if (!file || std::rename(tempFile, dataFile) != 0)
    {
        std::remove(tempFile);
        return false;
    }
    return true;
}
