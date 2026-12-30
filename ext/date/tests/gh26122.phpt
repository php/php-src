--TEST--
GH-26122 (DateTimeZone::getTransitions() includes computed transitions exactly on $timestampEnd)
--FILE--
<?php
$tz = new DateTimeZone('Europe/Vienna');

/* The first transition is stored in the time zone data, the others are computed
 * from the POSIX string */
foreach (['1995-09-24', '2026-10-25', '2036-10-26'] as $date) {
    $transition = strtotime("$date 01:00:00 UTC");

    foreach ([-1, 0, 1] as $offset) {
        echo "$date, end $offset:\n";
        foreach ($tz->getTransitions($transition - 86400, $transition + $offset) as $t) {
            echo "  {$t['time']} {$t['offset']} {$t['abbr']}\n";
        }
    }
}
?>
--EXPECT--
1995-09-24, end -1:
  1995-09-23T01:00:00+00:00 7200 CEST
1995-09-24, end 0:
  1995-09-23T01:00:00+00:00 7200 CEST
1995-09-24, end 1:
  1995-09-23T01:00:00+00:00 7200 CEST
  1995-09-24T01:00:00+00:00 3600 CET
2026-10-25, end -1:
  2026-10-24T01:00:00+00:00 7200 CEST
2026-10-25, end 0:
  2026-10-24T01:00:00+00:00 7200 CEST
2026-10-25, end 1:
  2026-10-24T01:00:00+00:00 7200 CEST
  2026-10-25T01:00:00+00:00 3600 CET
2036-10-26, end -1:
  2036-10-25T01:00:00+00:00 7200 CEST
2036-10-26, end 0:
  2036-10-25T01:00:00+00:00 7200 CEST
2036-10-26, end 1:
  2036-10-25T01:00:00+00:00 7200 CEST
  2036-10-26T01:00:00+00:00 3600 CET
