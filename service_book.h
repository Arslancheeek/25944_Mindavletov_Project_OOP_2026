#ifndef SERVICE_BOOK_H
#define SERVICE_BOOK_H

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

class Service
{
public:
    Service(const std::string& work, const std::string& plannedDate);
    virtual ~Service() = default;

    const std::string& work() const;
    const std::string& plannedDate() const;
    virtual bool isPlanned() const = 0;
    virtual void print(std::ostream& out) const = 0;
    virtual void save(std::ostream& out) const = 0;

protected:
    void saveStart(std::ostream& out) const;

private:
    std::string work_;
    std::string plannedDate_;
};

class PlannedService : public Service
{
public:
    PlannedService(const std::string& work, const std::string& plannedDate);
    bool isPlanned() const override;
    void print(std::ostream& out) const override;
    void save(std::ostream& out) const override;
};

class CompletedService : public Service
{
public:
    CompletedService(const std::string& work, const std::string& plannedDate,
                     const std::string& date, int mileage, const std::string& materials);
    bool isPlanned() const override;
    void print(std::ostream& out) const override;
    void save(std::ostream& out) const override;

private:
    std::string date_;
    int mileage_;
    std::string materials_;
};

class Car
{
public:
    Car(const std::string& plate, const std::string& model, const std::string& owner);
    const std::string& plate() const;
    const std::string& model() const;
    const std::string& owner() const;
    int serviceCount() const;
    const Service& service(int index) const;
    void print(std::ostream& out) const;

private:
    friend class ServiceBook;

    std::string plate_;
    std::string model_;
    std::string owner_;
    std::vector<std::unique_ptr<Service>> services_;
};

class ServiceBook
{
public:
    int carCount() const;
    int findCar(const std::string& plate) const;
    const Car& getCar(int index) const;
    bool addCar(const std::string& plate, const std::string& model, const std::string& owner);
    void planService(int carIndex, const std::string& work, const std::string& date);
    void recordWork(int carIndex, const std::string& work, const std::string& date,
                    int mileage, const std::string& materials);
    void finishService(int carIndex, int serviceIndex, const std::string& date,
                       int mileage, const std::string& materials);
    bool load();
    bool save() const;

private:
    std::vector<Car> cars_;
};

#endif
