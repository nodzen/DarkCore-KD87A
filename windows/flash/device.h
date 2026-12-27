#pragma once
// Walk up from HID collection, skip composite MI nodes, retain the physical
// port only.
static int usb_location(DEVINST node, wchar_t *dest, const wchar_t *prefix) {
  for (int i = 0; i < 12; i++) {
    wchar_t id[512];
    if (CM_Get_Device_IDW(node, id, 512, 0) != CR_SUCCESS)
      return 0;
    CharUpperBuffW(id, (DWORD)wcslen(id));
    if (!wcsncmp(id, prefix, wcslen(prefix)) && !wcsstr(id, L"&MI_")) {
      ULONG n = 2048, type = 0;
      memset(dest, 0, n);
      if (CM_Get_DevNode_Registry_PropertyW(node, CM_DRP_LOCATION_PATHS, &type, dest, &n, 0) !=
              CR_SUCCESS ||
          type != REG_MULTI_SZ || n < 4 || n > 2048 || dest[n / 2 - 1])
        return 0;
      return wcsstr(dest, L"USB(") != NULL;
    }
    DEVINST p;
    if (CM_Get_Parent(&p, node, 0) != CR_SUCCESS)
      return 0;
    node = p;
  }
  return 0;
}
static int location(DEVINST node, wchar_t *dest) {
  return usb_location(node, dest, L"USB\\VID_0416&PID_");
}
struct candidate {
  wchar_t name[1024], where[1024];
  unsigned count;
};
static int caps(HANDLE h, int boot) {
  HIDD_ATTRIBUTES a = {.Size = sizeof a};
  PHIDP_PREPARSED_DATA p;
  HIDP_CAPS c;
  if (!HidD_GetAttributes(h, &a) || a.VendorID != 0x416 ||
      a.ProductID != (boot ? 0x3f00 : 0xc345) || !HidD_GetPreparsedData(h, &p))
    return -1;
  int ok = HidP_GetCaps(p, &c) == HIDP_STATUS_SUCCESS;
  HidD_FreePreparsedData(p);
  if (!ok)
    return -1;
  if (!boot && (c.UsagePage != 0xff1b || c.Usage != 0x91))
    return 0;
  if (boot)
    return c.InputReportByteLength == 64 && c.OutputReportByteLength == 64 ? 1 : -1;
  return acceptable(1, 0, c.InputReportByteLength, c.OutputReportByteLength,
                    c.FeatureReportByteLength)
             ? 1
             : -1;
}
// Never select the first of several candidates. Reject an incomplete
// enumeration.
static int inspect(struct candidate *out, HDEVINFO set, SP_DEVICE_INTERFACE_DATA *id,
                   int boot) {
  DWORD n = 0;
  SetupDiGetDeviceInterfaceDetail(set, id, NULL, 0, &n, NULL);
  if (n < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA) || n > 65536)
    return 0;
  PSP_DEVICE_INTERFACE_DETAIL_DATA d = malloc(n);
  if (!d)
    return 0;
  d->cbSize = sizeof *d;
  SP_DEVINFO_DATA info = {.cbSize = sizeof info};
  int ok = SetupDiGetDeviceInterfaceDetail(set, id, d, n, NULL, &info);
  if (ok) {
    wchar_t *s = d->DevicePath;
    CharUpperBuffW(s, (DWORD)wcslen(s));
    int b = wcsstr(s, L"VID_0416&PID_3F00") != NULL;
    if (b || wcsstr(s, L"VID_0416&PID_C345")) {
      if (b != boot)
        ok = 0;
      else if (boot || wcsstr(s, L"&MI_02")) {
        HANDLE h =
            CreateFile(s, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
          ok = 0;
        else {
          int c = caps(h, boot);
          CloseHandle(h);
          if (c < 0)
            ok = 0;
          if (c == 1) {
            ok = wcslen(s) < 1024 && location(info.DevInst, out->where);
            if (ok) {
              wcscpy(out->name, s);
              out->count++;
            }
          }
        }
      }
    }
  }
  free(d);
  return ok;
}
static int connect_device(int boot, int first) {
  disconnect();
  GUID g;
  HidD_GetHidGuid(&g);
  HDEVINFO set = SetupDiGetClassDevs(&g, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
  if (set == INVALID_HANDLE_VALUE)
    return 0;
  struct candidate c = {0};
  int ok = 1;
  for (DWORD i = 0;; i++) {
    SP_DEVICE_INTERFACE_DATA id = {.cbSize = sizeof id};
    if (!SetupDiEnumDeviceInterfaces(set, NULL, &g, i, &id)) {
      ok = GetLastError() == ERROR_NO_MORE_ITEMS;
      break;
    }
    if (!inspect(&c, set, &id, boot)) {
      ok = 0;
      break;
    }
  }
  SetupDiDestroyDeviceInfoList(set);
  if (!ok || !same_route(c.count, first, boot || attempted, c.where, c.name, port, path))
    return 0;
  dev = CreateFile(c.name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                   FILE_FLAG_OVERLAPPED, NULL);
  if (dev == INVALID_HANDLE_VALUE)
    return 0;
  if (caps(dev, boot) != 1 || !HidD_FlushQueue(dev)) {
    disconnect();
    return 0;
  }
  if (first) {
    wcscpy(path, c.name);
    wcscpy(port, c.where);
  }
  return 1;
}
