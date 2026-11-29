--TEST--
GH-24235 (DateTime::createFromFormat() segfaults when "!" follows a parsed time zone and the passed zone is an abbreviation or offset)
--FILE--
<?php
date_default_timezone_set('Europe/London');

// Fallback zone is an abbreviation
var_dump(DateTime::createFromFormat('e !Y-m-d H:i', 'Europe/London 2024-10-27 01:30', new DateTimeZone('EST')));

// Fallback zone is an offset
var_dump(DateTime::createFromFormat('e !Y-m-d H:i', 'Europe/London 2024-10-27 01:30', new DateTimeZone('+01:00')));

// Trailing "!" after a parsed zone resets all fields (incl. the zone) to
// the Unix Epoch, then the fallback zone applies
var_dump(DateTime::createFromFormat('Y-m-d H:i e!', '2024-10-27 01:30 Europe/London', new DateTimeZone('EST')));

// Abbreviation parsed from the string, then reset
var_dump(DateTime::createFromFormat('T !Y-m-d H:i', 'CET 2024-10-27 01:30', new DateTimeZone('EST')));
?>
--EXPECTF--
object(DateTime)#%d (3) {
  ["date"]=>
  string(26) "2024-10-27 01:30:00.000000"
  ["timezone_type"]=>
  int(2)
  ["timezone"]=>
  string(3) "EST"
}
object(DateTime)#%d (3) {
  ["date"]=>
  string(26) "2024-10-27 01:30:00.000000"
  ["timezone_type"]=>
  int(1)
  ["timezone"]=>
  string(6) "+01:00"
}
object(DateTime)#%d (3) {
  ["date"]=>
  string(26) "1970-01-01 00:00:00.000000"
  ["timezone_type"]=>
  int(2)
  ["timezone"]=>
  string(3) "EST"
}
object(DateTime)#%d (3) {
  ["date"]=>
  string(26) "2024-10-27 01:30:00.000000"
  ["timezone_type"]=>
  int(2)
  ["timezone"]=>
  string(3) "EST"
}
