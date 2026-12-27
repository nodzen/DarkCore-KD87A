// Sample Esc relative to a known empty position before USB startup.
#define PORTB WORD(0x40004040)
#define PORTD WORD(0x400040c0)
#define ROW WORD(0x400048cc)
#define COLUMN(id) WORD(0x40004800u + 4u * (id))
static void settle(void) {
  for (volatile unsigned i = 0; i < 320; i++) {
  }
}
static unsigned sample(unsigned pin) {
  PORTD = (PORTD & ~0xc0u) | 0x40;
  settle();
  PORTD &= ~0xc0u;
  COLUMN(pin) = 0;
  settle();
  unsigned bit = ROW & 1;
  COLUMN(pin) = 1;
  return bit;
}
static int service_key(void) {
  unsigned clk = WORD(0x40000204);
  WORD(0x40000204) = clk | (10u << 24);
  unsigned b = PORTB, d = PORTD, pull = WORD(0x400040f0);
  COLUMN(28) = COLUMN(29) = ROW = 1;
  PORTB = (b & ~0xf000000u) | 0x5000000u;
  WORD(0x400040f0) = (pull & ~0xc0u) | 0x40;
  unsigned different = 0;
  for (unsigned i = 0; i < 6; i++) {
    unsigned baseline = sample(28);
    different += sample(29) != baseline;
  }
  PORTD = d;
  PORTB = b;
  WORD(0x400040f0) = pull;
  WORD(0x40000204) = clk;
  // KD87A White: empty PB12 is NOT an idle sensor. On this board
  // PB13 differs when released, and matches it while Esc is held.
  return different < 3;
}
static int installed(void) {
  // A fresh upload must start Native service mode so Flash can restore and verify field 15.
  const volatile uint8_t *data = (const volatile uint8_t *)0xde1c;
  for (unsigned i = 0; i < 32; i++) {
    unsigned c = data[i];
    if (c - '0' > 9 && (c | 32u) - 'a' > 5)
      return 0;
  }
  return 1;
}
