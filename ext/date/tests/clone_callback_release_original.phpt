--TEST--
Date __clone() callbacks can release the original object
--INI--
date.timezone=UTC
--FILE--
<?php
trait ReleaseOriginal {
    public function __clone() {
        $GLOBALS['original'] = null;
    }
}
class ReleaseDateTime extends DateTime { use ReleaseOriginal; }
class ReleaseDateTimeImmutable extends DateTimeImmutable { use ReleaseOriginal; }
class ReleaseDateTimeZone extends DateTimeZone { use ReleaseOriginal; }
class ReleaseDateInterval extends DateInterval { use ReleaseOriginal; }
class ReleaseDatePeriod extends DatePeriod { use ReleaseOriginal; }

$original = new ReleaseDateTime('2001-02-03 04:05:06 EST');
$copy = clone $original;
echo $copy->format('c T'), "\n";

$original = new ReleaseDateTimeImmutable('2001-02-03 04:05:06 EST');
$copy = clone $original;
echo $copy->format('c T'), "\n";

$original = new ReleaseDateTimeZone('EST');
$copy = clone $original;
echo $copy->getName(), "\n";

$original = new ReleaseDateInterval('P1Y2M3D');
$copy = clone $original;
echo $copy->format('%y %m %d'), "\n";

$original = new ReleaseDatePeriod(new DateTime('2001-02-03'), new DateInterval('P1D'), 1);
$copy = clone $original;
foreach ($copy as $date) {
    echo $date->format('Y-m-d'), "\n";
}
?>
--EXPECT--
2001-02-03T04:05:06-05:00 EST
2001-02-03T04:05:06-05:00 EST
EST
1 2 3
2001-02-03
2001-02-04
