--TEST--
IntlTimeZone and IntlCalendar preserve negative time zone offsets of less than one hour
--EXTENSIONS--
intl
--FILE--
<?php
foreach (['-00:01', '-00:30', '-00:59', '-01:30', '+00:30', '+00:00'] as $offset) {
    $tz = new DateTimeZone($offset);
    $date = new DateTime('2023-03-27 10:00:00', $tz);
    echo $offset, ' ', IntlTimeZone::fromDateTimeZone($tz)->getRawOffset(), ' ',
        IntlCalendar::fromDateTime($date)->getTimeZone()->getRawOffset(), "\n";
}
?>
--EXPECT--
-00:01 -60000 -60000
-00:30 -1800000 -1800000
-00:59 -3540000 -3540000
-01:30 -5400000 -5400000
+00:30 1800000 1800000
+00:00 0 0
