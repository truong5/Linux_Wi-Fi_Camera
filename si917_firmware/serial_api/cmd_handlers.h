#ifndef CMD_HANDLER_H_
#define CMD_HANDLER_H_

#include "serial_api.h"

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************
/*! \typedef br_cmd_handler_t
 *  \brief Function pointer type for command handlers.
 *
 *  \param[in] cmd_data Pointer to command data.
 *  \param[in] len Length of the data.
 */
typedef void (*cmd_handler_t)(const uint8_t*, const uint32_t len);

/*! \typedef cmd_main_func_t
 *  \brief Function pointer type for command main processing.
 *
 */
typedef void (*cmd_main_func_t)(void);

/*! \struct cmd_handler_map_t
 *  \brief Structure for mapping a command to its handler and activation flag.
 *
 *  \var cmd_handler_map_t::cmd
 *  Member 'cmd' is the command identifier.
 *
 *  \var cmd_handler_map_t::pCb_act
 *  Pointer to the callback activation flag.
 *
 *  \var cmd_handler_map_t::pHandler
 *  Function pointer to the command handler.
 */
typedef struct {
  uint8_t cmd;
  bool *pCb_act;
  cmd_handler_t pHandler;
  cmd_main_func_t *pMain_ptr;
} cmd_handler_map_t;

/*! \enum cmd_ret_t
 *  \brief Return codes for command operations.
 */
typedef enum {
    CMD_RET_OK, /**< Command returned successfully */
    CMD_RET_ERROR, /**< Internal error occurred */
    CMD_RET_TIMEOUT, /**< Command timed out */
    CMD_RET_UNSUPPORTED, /**< Command not supported */
    CMD_RET_EVENT_NOT_ACTIVE, /**< Event not active */
    CMD_RET_PACKETS_STATE_ERROR, /**< Packet state error */
    CMD_RET_PACKETS_SEQ_NUM_ERROR, /**< Packet sequence number error */
    CMD_RET_PACKETS_CHECKSUM_ERROR, /**< Packet checksum error */
    CMD_RET_INVALID_PARAM, /**< Maximum return value */
} cmd_ret_t;

//******************************************************************************
//                          DEFINES
//******************************************************************************
/** \brief Begin command handler map array initialization. */
#define BEGIN_CMD      const cmd_handler_map_t cmd_handler_map[] = {

/** \brief End command handler map array initialization. */
#define END_CMD        };

/** \brief Identifier for the command map size. */
#define SIZEOF_CMD     (sizeof(cmd_handler_map) / sizeof(cmd_handler_map_t))

/** \brief Macro to add a command handler mapping entry for a given command. Default main ptr is NULL */
#define ADD_CMD(cmd)   { cmd, &cmd_cb_act_##cmd, cmd_handler_fcn_##cmd, &cmd_pmain_fcn_##cmd },

/** \brief Macro to define structures and functions for a command's processing. */
#define DEFINE_CMD(cmd)   \
  static bool cmd_cb_act_##cmd = false; \
  static cmd_main_func_t cmd_pmain_fcn_##cmd = NULL; \
  static void cmd_handler_fcn_##cmd( \
      __attribute__((unused)) const uint8_t* cmd_data, \
      __attribute__((unused)) const uint32_t len); \
  static void cmd_handler_fcn_##cmd( \
      __attribute__((unused)) const uint8_t* cmd_data, \
      __attribute__((unused)) const uint32_t len)

/** \brief Bit position for the command callback register. */
#define CMD_CB_REG_SHIFT            0

/** \brief Macro to set the command callback register to active. */
#define CMD_CB_REG_SET(data)     data[CMD_CB_REG_SHIFT] = 1

/** \brief Macro to clear the command callback register (set inactive). */
#define CMD_CB_REG_CLR(data)     data[CMD_CB_REG_SHIFT] = 0

/** \brief Macro to check if a command callback is registered. */
#define CMD_CB_REGISTERED(data)  data[CMD_CB_REG_SHIFT]

//******************************************************************************
//                          PUBLIC FUNCTION
//******************************************************************************
cmd_ret_t cmd_dispatch(const uint8_t cmd, const uint8_t *data, const uint8_t len);
void cmd_handler(void);
cmd_ret_t cmd_activate_callback(const uint8_t cmd, bool en);
cmd_ret_t cmd_callback_activated(const uint8_t cmd, bool *en);
cmd_ret_t cmd_set_cmd_mainFunc(const uint8_t cmd, cmd_main_func_t pMain);

#endif // CMD_HANDLER_H_
