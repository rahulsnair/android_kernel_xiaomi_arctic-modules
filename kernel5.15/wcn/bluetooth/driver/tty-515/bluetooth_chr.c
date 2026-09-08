/******************************************************************************
 *
 *  Copyright (C) 2025 Unisoc, Inc.
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at:
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/

#define LOG_TAG "bt_chr"

//#include <log/log.h>
//#include <arpa/inet.h>
//#include <netinet/in.h>
//#include <stdbool.h>
//#include <stdio.h>
//#include <stdlib.h>
//#include <string.h>
//#include <unistd.h>
//#include <signal.h>
//#include <inttypes.h>
//#include "bt_vendor_lib.h"
//#include <pthread.h>
//#include <cutils/sockets.h>
//#include <map>
//#include <thread>
//#include <iostream>
//#include <mutex>
//#include <condition_variable>
//#include "string.h"
#include "bluetooth_chr.h"
#include "unisoc_bt_log.h"
#include "wcn_bus.h"

void check_bt_chr_event(unsigned char *receive_data_ptr, int size){
    if (receive_data_ptr == NULL){
      pr_info("%s: receive_data_ptr == NULL", __func__);
      return;
    }
    /************************chr event***************************/
    //case 1:spec_err_code
    //Particular attention:disconnect complete error code in it's reason
    //Rvcd Command Complete（Write Link Policy Settings）:(receive_data_ptr[1] == 0x0e) && (receive_data_ptr[6] != WCN_BT_SUCCESS)
    //Rcvd Read Remote Supported Features /**/
    //Rcvd Disconnect Complete
    //Authentication failure：：rcvd Simple Pairing Complete || rcvd Authentication Complete
    if ((size >= 7) && (((receive_data_ptr[1] == 0x0e) && (receive_data_ptr[6] != WCN_BT_SUCCESS)) || ((receive_data_ptr[1] == 0x05) && (receive_data_ptr[6] != WCN_BT_SUCCESS)))){
      sprdwcn_bus_chr_report(WCN_SOURCE_BTWF, WCN_CHR_ERROR, receive_data_ptr[6]+0x40000, receive_data_ptr, size);
    }
    if ((size >= 4) && ((receive_data_ptr[1] == 0x06) || (receive_data_ptr[1] == 0x036)) && (receive_data_ptr[3] == 0x05)) {
      sprdwcn_bus_chr_report(WCN_SOURCE_BTWF, WCN_CHR_ERROR, receive_data_ptr[3]+0x40000, receive_data_ptr, size);
    }

    //case 2:bqr_err_code
    //Raw data:FF  total_length  58  Quality_Report_Id event_parameter_2~ event_parameter_N
    if((size >= 4) && receive_data_ptr[1] == 0xFF && receive_data_ptr[3] == 0x58) {
      sprdwcn_bus_chr_report(WCN_SOURCE_BTWF, WCN_CHR_WARN, receive_data_ptr[4]+0x41000, receive_data_ptr, size);
    }

    //case 3:hardware_err_code
    //(04(hci event)) 10(hardware error) 01(length) 25(hardware code)
    if(receive_data_ptr[1] == 0x10) {
      sprdwcn_bus_chr_report(WCN_SOURCE_BTWF, WCN_CHR_ERROR, receive_data_ptr[3]+0x42000, receive_data_ptr, size);
    }

    //case 4:native crash

    //case 5:BLE
    /*****************************************************/
}