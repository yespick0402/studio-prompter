#include "output_power.hpp"
// Preserve compilation on other platforms; do not pretend to protect an
// output session without a supported native power implementation.
namespace prompter::output {
PowerLease::~PowerLease()=default;
bool PowerLease::acquire(){return false;}
bool PowerLease::release(){return true;}
std::unique_ptr<PowerWatch> createPowerWatch(quintptr,std::function<void(PowerEvent)>){return {};}
}
