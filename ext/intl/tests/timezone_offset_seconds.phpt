--TEST--
IntlTimeZone and IntlCalendar preserve seconds in fixed time zone offsets
--EXTENSIONS--
intl
--FILE--
<?php
foreach (['-00:00:30', '+00:00:01', '-00:01:30', '+01:02:03', '-23:59:59', '+05:30'] as $offset) {
    $tz = new DateTimeZone($offset);
    $date = new DateTime('2023-03-27 10:00:00', $tz);
    $intl = IntlTimeZone::fromDateTimeZone($tz);
    echo $intl->getID(), ' ', $intl->getRawOffset(), ' ',
        IntlCalendar::fromDateTime($date)->getTimeZone()->getRawOffset(), "\n";
}
?>
--EXPECT--
GMT-00:00:30 -30000 -30000
GMT+00:00:01 1000 1000
GMT-00:01:30 -90000 -90000
GMT+01:02:03 3723000 3723000
GMT-23:59:59 -86399000 -86399000
GMT+05:30 19800000 19800000
