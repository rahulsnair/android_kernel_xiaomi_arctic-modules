/******************************************************************************
 *
 *  Copyright (C) 2024 Unisoc, Inc.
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

#pragma once

#ifdef __cplusplus
extern "C" {
#endif
void check_bt_chr_event(unsigned char *receive_data_ptr, int size);

/********test framework struct*********/
/*
typedef struct
{
    uint32_t event_id; // 错误小类
    uint32_t ref_count;
    uint32_t event_content_len;
    uint32_t version; //1
    char * event_content;
}bt_chr_ind_msg_struct;
*/

//HAL      0x2000 - 0x2FFF
//KENEL    0x3000 - 0x3FFF
//HARDWARE 0x4000 - 0x4FFF
typedef enum{
    BT_SPEC_ERROR = 0,//0x4000 - 0x40FF
    BT_BQR_ERROR,     //0x4100 - 0x41FF
    BT_HARDWARE_ERROR,//0x4200 - 0x42FF
    BT_NATIVE_CRASH,  //0x4300 - 0x43FF
    BT_BLE_ERROR,     //0x2000 - 0x20FF
}wcn_bt_chr_error;

typedef enum{
    WCN_BT_SUCCESS = 0,
    WCN_BT_ERROR,
}wcn_bt_status;

//0x4000 - 0x40FF
typedef enum{
#ifndef NO_ERROR
    NO_ERROR = 0x4000,                       /* No Error */
#endif
    ILLEGAL_COMMAND = 0x4001,                /* Illegal Command */
    NO_CONNECTION = 0x4002,                  /* No Connection   */
    HARDWARE_FAILURE = 0x4003,               /* Hardware Failure */
    PAGE_TIMEOUT = 0x4004,                   /* Page Timeout Occurred */
    AUTHENTICATION_FAILURE = 0x4005,         /* Authentication Failed */
    PIN_MISSING = 0x4006,                    /* PIN missing */
    MEMORY_FULL = 0x4007,                    /* Out of memory */
    CONNECTION_TIMEOUT = 0x4008,             /* Connection timed out */
    MAX_NUM_CONNECTIONS = 0x4009,            /* Maximum number of connections exceeded */
    MAX_NUM_SCO      = 0x400A,               /* Maximum number of SCO connections exceeded */
    ACL_ALREADY_EXISTS = 0x400B,             /* Maximum number of ACL connections exceeded */
    COMMAND_DISALLOWED = 0x400C,             /* Command was disallowed */
    HOST_REJECT_LIMITED_RESOURCES = 0x400D,    /* Host rejected, due to limited resources */
    CONNECTED_REJECT_DUE_TO_SECURITY = 0x400E, /* Host rejected, due to security issues */
    HOST_REJECT_PERSONAL_DEVICE = 0x400F,      /* Host rejected, personal device */
    CONNECTION_ACCEPT_TIMEOUT = 0x4010,        /* Host timed out */
    UNSUPPORTED_FEATURE  = 0x4011,             /* Stack does not support this feature */
    INVALID_HCI_PARAMETERS = 0x4012,           /* Illegal HCI parameter(s) in request */
    REMOTE_USER_TERMINATED_CONNECTION = 0x4013, /* Remote user terminated the connection */
    REMOTE_RESOURCES_TERMINATED_CONNECTION = 0x4014, /* Remote rejected, limited resources */
    REMOTE_POWER_TERMINATED_CONNECTION = 0x4015,     /* Remote rejected, limited power */
    LOCAL_TERMINATED_CONNECTION = 0x4016,      /* local device terminated connection */
    REPEATED_ATTEMPTS = 0x4017,                /* max number of repeated attempts exceeded */
    PAIRING_NOT_ALLOWED = 0x4018,              /* pairing not allowed */
    UNKNOWN_LMP_PDU = 0x4019,                  /* unknown type of lmp pdu*/
    UNSUPPORTED_REMOTE_FEATURE = 0x401A,       /* unsupported lmp feature */
    SCO_OFFSET_REJECTED  = 0x401B,             /* rejected, sco offset unsuitable */
    SCO_INTERVAL_REJECTED = 0x401C,            /* rejected, sco interval unsuitable*/
    SCO_AIR_MODE_REJECTED = 0x401D,            /* rejected, sco air-mode unsuitable */
    INVALID_LMP_PARAMETERS = 0x401E,           /* invalid lmp parameters */
    UNSPECIFIED_ERROR = 0x401F,                /* unspecified error */
    UNSUPPORTED_PARAMETER_VALUE = 0x4020,      /* unsupported parameter value */
    ROLE_CHANGE_NOT_ALLOWED = 0x4021,
    LMP_RESPONSE_TIMEOUT = 0x4022,
    LMP_ERROR_TRANSACTION_COLLISION = 0x4023,  /* used by Master when both LMs initiate the same procedure simultaneously */
    LMP_PDU_NOT_ALLOWED = 0x4024,
    ENCRYPTION_MODE_NOT_ACCEPTABLE = 0x4025,
    UNIT_KEY_USED = 0x4026,
    QOS_NOT_SUPPORTED = 0x4027,
    INSTANT_PASSED = 0x4028,
    PAIRING_WITH_UNIT_KEY_NOT_SUPPORTED = 0x4029,
    /*
     * V1.2 Error Codes
     */
    EC_DIFFERENT_TRANSACTION_COLLISION = 0x402A,
    EC_INSUFFICIENT_RESOURCES_FOR_SCATTER_MODE_REQUEST = 0x402B,
    EC_QOS_UNACCEPTABLE_PARAMETER = 0x402C,
    EC_QOS_REJECTED = 0x402D,
    EC_CHANNEL_CLASSIFICATION_NOT_SUPPORTED = 0x402E,
    EC_INSUFFICIENT_SECURITY = 0X402F,
    EC_PARAMETER_OUT_OF_MANDATORY_RANGE = 0X4030,
    EC_SCATTER_MODE_NO_LONGER_REQUIRED = 0x4031,
    EC_ROLE_SWITCH_PENDING = 0x4032,
    EC_SCATTER_MODE_PARAMETER_CHANGE_PENDING = 0x4033,
    EC_RESERVED_SLOT_VIOLATION = 0X4034,
    EC_ROLE_SWITCH_FAILED = 0x4035,
    /*
     * V2.1 Error Codes
     */
    EC_EXTENDED_INQUIRY_RESPONSE_TOO_LARGE = 0x4036,
    EC_SSP_NOT_SUPPORTED_BY_HOST = 0x4037,
    EC_HOST_BUSY_PAIRING = 0x4038,
    /*
     * V4.0 Error Codes
     */
    EC_CONNECTION_REJECTED_DUE_TO_NO_SUITABLE_CHANNEL_FOUND = 0x4039,
    EC_CONTROLLER_BUSY = 0x403A,
    EC_UNACCEPTABLE_CONNECTION_INTERVAL = 0x403B,
    EC_DIRECTED_ADVERTISING_TIMEOUT = 0x403C,
    EC_CONNECTION_TERMINATED_DUE_TO_MIC_FAILURE = 0x403D,
    EC_CONNECTION_FAILED_TO_BE_ESTABLISHED = 0x403E,
    EC_MAC_CONNECTION_FAILED = 0x403F,
//#if  (PRH_BS_CFG_SYS_BT5p0_LE_ADVERTISING_EXTENSION == 1)
    /*
     * BT5.0 Error Codes
     */
    UNKNOW_ADERTISING_IDENTIFIER = 0x4042,
    LIMIT_REACHED = 0x4043,
    OPERATION_CANCELLED_BY_HOST = 0x4044,
    PACKET_TOO_LONG = 0x4045,
//#endif
    /*
     * Extensions, used for Parthus Abstract Test Suites
     * Values never used and hence relocatable!
     */
    PRTH_TEST_PASSED_DEVIATED,
    PRTH_TEST_FAILED,
    /*
     * Test results that don't result in failure
     */
    PRTH_TEST_IS_INCOMPLETE,
    PRTH_TEST_DUPLICATE,
    PRTH_TEST_REQUIRES_HARDWARE,
    PRTH_TEST_IS_OBSOLETE,
    PRTH_TEST_IS_AMBIGUOUS,
    PRTH_TEST_NOT_SUPPORTED,
    PRTH_TEST_NOT_DEFINED,
    PRTH_TEST_LMP_FEATURE_IS_SUPPORTED,
    PRTH_TEST_LMP_FEATURE_IS_NOT_SUPPORTED,
    PRTH_TEST_SYS_FEATURE_IS_SUPPORTED,
    PRTH_TEST_SYS_FEATURE_IS_NOT_SUPPORTED,
    PRTH_TEST_SKIPPED,
    PRTH_TEST_IP_DEVELOPMENT_FAILURE,
    /*
     * Status to skip CMD status event with NO_ERROR
     * SKIP_CMD_STATUS
     */
}spec_err_code;


//0x4100 - 0x41FF
typedef enum
{
    QUALITY_REPORT_ID_MONITOR_MODE = 0x4101,
    QUALITY_REPORT_ID_APPROACH_LSTO = 0x4102,
    QUALITY_REPORT_ID_A2DP_AUDIO_CHOPPY = 0x4103,
    QUALITY_REPORT_ID_SCO_VOICE_CHOPPY = 0x4104,
    //ESCO_VOICE_CHOPPY,
    QUALITY_REPORT_ID_ROOT_INFLAMMATION = 0x4105,//BT stack will record the event when HAL/Controller generate serious mistake, then restart and report it
    QUALITY_REPORT_ID_LMP_LL_MESSAGE_TRACE = 0x4111,
    QUALITY_REPORT_ID_BT_SCHEDULING_TRACE = 0x4112,
    QUALITY_REPORT_ID_CONTROLLER_DBG_INFO = 0x4113,
}bqr_err_code;


//0x4200 - 0x42FF
typedef enum{
    None_Error = 0x4200,
    UART_OVERRUN,
    RX_PDU_MALFORMED,
    INVALID_DEVICE_LINK,
    MSS_FAIL,
    DEBUG_CLK_READ,
    STACK_CORRUPTION,
    UART_FRAMING,
    INVALID_LMP_LINK,
    INVALID_PICONET_LINK,
    INCORRECT_RADIO_VERSION,
    SCHEDULER_CONFIGURATION,
    INCORRECT_TABASCO_VERSION,
    INCORRECT_CTRLSTATE,
    OUT_OF_LMP_TIMERS,
    INCORRECT_SUPER_STATE,
    CORRUPTION_OF_LMP_TIMERS,
    CORRUPTION_OF_QUEUES,
    OUT_OF_LMP_QUEUE_BUFFERS,
    LMP_QUEUE_CORRUPTED,
    OUT_OF_LE_LLC_QUEUE_BUFFERS,
    LE_LLC_QUEUE_CORRUPTED,
}hardware_err_code;

#ifdef __cplusplus
}
#endif
