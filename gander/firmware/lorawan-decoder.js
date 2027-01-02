function decodeUplink(input) {
  const b = input.bytes;
  const events = [null, 'alarm', 'tamper', 'mains_lost', 'battery_low', 'armed',
                  'disarmed', 'wrong_code', 'fault', 'restored', 'bypass', 'refused', 'cleared', 'alive',
                  'battery_test_due'];
  const states = ['disarmed', 'arming', 'armed_away', 'armed_home', 'pending', 'triggered'];
  if (input.fPort !== 10 || !b || b.length !== 10 || b[0] < 17 || b[0] > 30 ||
      b[1] > 5 || b[2] > 11 || b[3] > 7) return {errors: ['Invalid Gander event']};
  return {data: {
    event: events[b[0]-16], panel: states[b[1]], zone: b[2],
    mains: !!(b[3]&1), low: !!(b[3]&2), trouble: !!(b[3]&4),
    sequence: ((b[4]*256+b[5])*256+b[6])*256+b[7], battery_mv: b[8]*256+b[9]
  }};
}
