--TEST--
IntlCalendar::fromDateTime() retains milliseconds on both sides of the Unix epoch
--EXTENSIONS--
intl
--FILE--
<?php
foreach (['1970-01-01 00:00:00.123456 UTC', '1969-12-31 23:59:59.999 UTC'] as $input) {
    var_dump(IntlCalendar::fromDateTime(new DateTime($input))->getTime());
    var_dump(IntlCalendar::fromDateTime($input)->getTime());
}
?>
--EXPECT--
float(123)
float(123)
float(-1)
float(-1)
