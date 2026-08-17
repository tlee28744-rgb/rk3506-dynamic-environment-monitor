#ifndef RK3506_TIME_SERVICE_H
#define RK3506_TIME_SERVICE_H

#include "protocol_defs.h"

int time_service_set(const ProtocolDateTime *date_time, int mock_enabled);

#endif
