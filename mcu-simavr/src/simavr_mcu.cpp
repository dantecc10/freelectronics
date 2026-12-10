// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_mcu/simavr_mcu.hpp"

extern "C" {
#include <simavr/avr_ioport.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
}

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
#include <utility>

#ifdef _WIN32
    #include <fcntl.h>
    #include <io.h>
#else
    #include <fcntl.h>
    #include <unistd.h>
#endif

namespace freelectronics::mcu {
namespace {

/// "PB5" -> ('B', 5). También acepta "PORTB5".
bool parse_pin(std::string_view pin, char& port, int& bit) {
    std::string text(pin);
    if (text.size() >= 4 && text.rfind("PORT", 0) == 0) {
        text.erase(0, 4);
    }
    if (text.size() != 3) {
        return false;
    }
    port = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    if (text[1] != 'P') {
        return false;
    }
    if (text[2] < '0' || text[2] > '7') {
        return false;
    }
    bit = text[2] - '0';
    return port >= 'A' && port <= 'F';
}

std::string pin_name(char port, int bit) {
    return std::format("P{}{}", port, bit);
}

/// simavr imprime "Loaded ..." directamente en stdout, lo que rompe el
/// transporte stdio del servidor MCP. Se silencia solo durante la carga.
class StdoutSuppressor {
public:
    StdoutSuppressor() {
        std::fflush(stdout);
#ifdef _WIN32
        saved_ = _dup(_fileno(stdout));
        FILE* null = nullptr;
        freopen_s(&null, "nul", "w", stdout);
#else
        saved_ = dup(STDOUT_FILENO);
        const int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDOUT_FILENO);
            close(null_fd);
        }
#endif
    }
    ~StdoutSuppressor() {
        std::fflush(stdout);
#ifdef _WIN32
        _dup2(saved_, _fileno(stdout));
        _close(saved_);
#else
        dup2(saved_, STDOUT_FILENO);
        close(saved_);
#endif
    }

private:
    int saved_ = -1;
};

}  // namespace

struct SimAvrMcu::Impl {
    std::string default_mcu;
    std::string loaded_mcu;
    avr_t* avr = nullptr;
    elf_firmware_t firmware{};
    std::map<avr_irq_t*, std::string> pin_by_irq;
    std::vector<PinTransition> pending;
    std::vector<std::string> output_pins_cache;

    explicit Impl(std::string hint) : default_mcu(std::move(hint)) {}

    ~Impl() {
        if (avr != nullptr) {
            avr_terminate(avr);
            std::free(avr);
            avr = nullptr;
        }
    }

    static void on_pin_change(avr_irq_t* irq, std::uint32_t value, void* param) {
        auto* self = static_cast<Impl*>(param);
        if (self == nullptr || self->avr == nullptr) {
            return;
        }
        const auto it = self->pin_by_irq.find(irq);
        if (it == self->pin_by_irq.end()) {
            return;
        }
        PinTransition transition;
        transition.pin = it->second;
        transition.level = value != 0;
        transition.cycle = self->avr->cycle;
        transition.time_s = static_cast<double>(transition.cycle) /
                            static_cast<double>(std::max<std::uint32_t>(self->avr->frequency, 1));
        self->pending.push_back(std::move(transition));
    }

    void register_pins() {
        pin_by_irq.clear();
        output_pins_cache.clear();
        for (char port = 'A'; port <= 'D'; ++port) {
            for (int bit = 0; bit < 8; ++bit) {
                avr_irq_t* irq = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(port), bit);
                if (irq == nullptr) {
                    continue;
                }
                pin_by_irq[irq] = pin_name(port, bit);
                avr_irq_register_notify(irq, &on_pin_change, this);
            }
            avr_ioport_state_t state{};
            if (avr_ioctl(avr, AVR_IOCTL_IOPORT_GETSTATE(port), &state) == 0) {
                for (int bit = 0; bit < 8; ++bit) {
                    if ((state.ddr & (1U << bit)) != 0) {
                        output_pins_cache.push_back(pin_name(port, bit));
                    }
                }
            }
        }
    }
};

SimAvrMcu::SimAvrMcu(std::string default_mcu)
    : impl_(std::make_unique<Impl>(std::move(default_mcu))) {}

SimAvrMcu::~SimAvrMcu() = default;

std::string SimAvrMcu::mcu_type() const {
    return impl_->loaded_mcu.empty() ? impl_->default_mcu : impl_->loaded_mcu;
}

bool SimAvrMcu::load_firmware(const std::filesystem::path& path, double clock_hz,
                              std::string* error) {
    impl_->firmware = elf_firmware_t{};
    StdoutSuppressor silence;
    if (elf_read_firmware(path.c_str(), &impl_->firmware) != 0) {
        if (error != nullptr) {
            *error = "simavr no pudo leer el firmware: " + path.string();
        }
        return false;
    }

    const std::string mcu = impl_->firmware.mmcu[0] != '\0' ? impl_->firmware.mmcu
                                                            : impl_->default_mcu;
    impl_->avr = avr_make_mcu_by_name(mcu.c_str());
    if (impl_->avr == nullptr) {
        if (error != nullptr) {
            *error = "simavr no conoce el MCU '" + mcu + "'";
        }
        return false;
    }
    impl_->loaded_mcu = mcu;

    impl_->avr->frequency = clock_hz > 0.0 ? static_cast<std::uint32_t>(clock_hz)
                                           : impl_->firmware.frequency;
    if (impl_->avr->frequency == 0) {
        impl_->avr->frequency = 16000000;
    }
    avr_init(impl_->avr);
    avr_load_firmware(impl_->avr, &impl_->firmware);
    impl_->register_pins();
    return true;
}

bool SimAvrMcu::advance_to(double time_s, std::vector<PinTransition>* transitions,
                           std::string* error) {
    if (impl_->avr == nullptr) {
        if (error != nullptr) {
            *error = "simavr no está inicializado";
        }
        return false;
    }
    impl_->pending.clear();
    const auto target = static_cast<std::uint64_t>(
        time_s * static_cast<double>(impl_->avr->frequency));
    constexpr std::uint64_t kSafetyLimit = 2'000'000'000ULL;
    while (impl_->avr->cycle < target) {
        avr_run(impl_->avr);
        if (impl_->avr->cycle > target + kSafetyLimit) {
            if (error != nullptr) {
                *error = "simavr superó el límite de ciclos";
            }
            return false;
        }
    }
    if (transitions != nullptr) {
        transitions->insert(transitions->end(), impl_->pending.begin(), impl_->pending.end());
    }
    return true;
}

void SimAvrMcu::set_digital_input(std::string_view pin, bool level) {
    if (impl_->avr == nullptr) {
        return;
    }
    char port = 0;
    int bit = 0;
    if (!parse_pin(pin, port, bit)) {
        return;
    }
    avr_ioport_external_t external{};
    external.name = static_cast<unsigned long>(port);
    external.mask = static_cast<unsigned long>(1U << bit);
    external.value = level ? static_cast<unsigned long>(1U << bit) : 0UL;
    avr_ioctl(impl_->avr, AVR_IOCTL_IOPORT_SET_EXTERNAL(port), &external);
}

std::vector<std::string> SimAvrMcu::output_pins() const {
    if (impl_->avr == nullptr) {
        return {};
    }
    // DDRx se configura en tiempo de ejecución, así que se consulta al vivir el firmware.
    std::vector<std::string> pins;
    for (char port = 'A'; port <= 'D'; ++port) {
        avr_ioport_state_t state{};
        if (avr_ioctl(impl_->avr, AVR_IOCTL_IOPORT_GETSTATE(port), &state) != 0) {
            continue;
        }
        for (int bit = 0; bit < 8; ++bit) {
            if ((state.ddr & (1U << bit)) != 0) {
                pins.push_back(pin_name(port, bit));
            }
        }
    }
    return pins;
}

double SimAvrMcu::current_time_s() const {
    if (impl_->avr == nullptr) {
        return 0.0;
    }
    return static_cast<double>(impl_->avr->cycle) /
           static_cast<double>(std::max<std::uint32_t>(impl_->avr->frequency, 1));
}

}  // namespace freelectronics::mcu
