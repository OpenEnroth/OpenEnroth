#pragma once

#include <string>
#include <functional>
#include <any>

#include "Library/Signals/Signal.h"

#include "ConfigFwd.h"

class AnyConfigEntry : public SignalEndpoint {
 public:
    using Validator = std::function<std::any(std::any)>;

    AnyConfigEntry(ConfigSection *section, std::string_view name, std::string_view description, AnyHandler *handler,
                   std::any defaultValue, Validator validator);
    virtual ~AnyConfigEntry() = default;

    const std::type_info &type() const {
        return _defaultValue.type();
    }

    const std::any &defaultValue() const {
        return _defaultValue;
    }

    const std::any &value() const {
        return _value;
    }

    void setValue(std::any value);

    void reset() {
        _value = _defaultValue;
    }

    std::string defaultString() const;

    std::string string() const;

    void setString(std::string_view value);

    ConfigSection *section() const {
        return _section;
    }

    const std::string &name() const {
        return _name;
    }

    const std::string &description() const {
        return _description;
    }

    /**
     * @return                          Signal for each change through `setValue()`. `reset()` doesn't emit it.
     */
    [[nodiscard]] SignalView<> changed() {
        return _changed.view();
    }

 protected:
    Validator validator() const {
        return _validator;
    }

 private:
    ConfigSection *_section = nullptr;
    std::string _name;
    std::string _description;
    AnyHandler *_handler = nullptr;
    std::any _defaultValue;
    std::any _value;
    Validator _validator = nullptr;
    Signal<> _changed;
};
