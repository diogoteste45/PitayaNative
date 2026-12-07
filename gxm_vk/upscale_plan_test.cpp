#include "upscale_plan.hpp"
int main() {
    using namespace pitaya;
    auto p=plan_upscale({480,272},{961,545},4096,65535,65535);
    if(!p||p->groups.width!=121||p->groups.height!=69||p->intermediateBytes!=961ull*545*4) return 1;
    if(plan_upscale({0,272},{960,544},4096,65535,65535)) return 2;
    if(plan_upscale({960,544},{480,272},4096,65535,65535)) return 3;
    if(plan_upscale({480,272},{960,544},512,65535,65535)) return 4;
    if(plan_upscale({480,272},{960,544},4096,119,65535)) return 5;
    return 0;
}
