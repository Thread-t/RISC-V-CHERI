/*spandan---------------------------------------------------*/
#ifndef TLM_UTILS_PAYLOAD_EXTENSION_INCLUDED
#define TLM_UTILS_PAYLOAD_EXTENSION_INCLUDED

#pragma once

#include <tlm>

namespace tlm_utils {

enum class Type : uint8_t {
    RESET,
    DATA,
    TAG,
    TAGROOT,
    CAPABILITY,
};

class PayloadExtension : public tlm::tlm_extension<PayloadExtension> {

    public:

    //enum class Type { DATA, TAG, TAGROOT, CAPABILITY };
    Type payload_type;

    PayloadExtension() {
        payload_type = Type::DATA; //default is DATA
    }

    tlm::tlm_extension_base* clone() const {
        auto *ext = new PayloadExtension();
        ext->payload_type = this->payload_type;
        return (ext);
    }

    void copy_from(tlm::tlm_extension_base const & ext) {
        *this = static_cast<const PayloadExtension &>(ext);
    }
};

}

#endif
/*spandan---------------------------------------------------*/