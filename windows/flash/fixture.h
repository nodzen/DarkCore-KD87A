#pragma once
// Offline test peer only. No captured identifiers or device data.
#define FIELD_TEST "0123456789ABCDEF0123456789ABCDEF"
static byte app_trace[][65] = {
#define IDENTIFY                                                                               \
  {0, 1, 1}, {1, 1, 1, 0, 0, 0, 1, 0, 2, 1}, {0, 1, 13}, {1, 1, 13, 0, 0, 0, 50},              \
      {1, 1, 13, 0, 0, 1, 50}
#define READ_FIELD {0, 1, 21}, {1, 1, 21, 0, 0, 0, 32}
    IDENTIFY,
    READ_FIELD,
    IDENTIFY,
    READ_FIELD,
    {0, 1, 1},
    {1, 1, 1, 0, 0, 0, 1, 0, 2, 1},
    {0, 1, 11},
    {0, 1, 1},
    {1, 1, 1, 0, 0, 0, 1, 0, 2, 1},
    {0, 1, 13},
    {1, 1, 13, 0, 0, 0, 50},
    {1, 1, 13, 0, 0, 1, 50},
    {0, 1, 22, 0, 0, 0, 32}};
static void prepare_fixture(void) {
  for (unsigned i = 0; i < sizeof(app_trace) / sizeof(app_trace[0]); i++) {
    byte *p = app_trace[i] + 1;
    if (p[1] == 13 && app_trace[i][0])
      strcpy((char *)p + 6,
             p[4] ? "May  4 2023,14:09:25" : "M252,01,KB,JC,GK8110DPRGB,V1.04.01");
    if (p[5] == 32)
      memcpy(p + 6, FIELD_TEST, 32);
  }
}
