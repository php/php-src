--TEST--
Date clone callbacks can initialize an uninitialized clone
--INI--
date.timezone=UTC
--FILE--
<?php
trait UninitializedCloneCallback {
    public function __construct() {}
    public function __clone() {
        echo static::class, " callback\n";
        $this->initialize();
    }
}
class UninitializedDateTime extends DateTime {
    use UninitializedCloneCallback;
    public function initialize(): void { parent::__construct('2040-05-06'); }
}
class UninitializedDateTimeImmutable extends DateTimeImmutable {
    use UninitializedCloneCallback;
    public function initialize(): void { parent::__construct('2040-05-06'); }
}
class UninitializedDateTimeZone extends DateTimeZone {
    use UninitializedCloneCallback;
    public function initialize(): void { parent::__construct('Asia/Tokyo'); }
}
class UninitializedDateInterval extends DateInterval {
    use UninitializedCloneCallback;
    public function initialize(): void { parent::__construct('P9D'); }
}
class UninitializedDatePeriod extends DatePeriod {
    use UninitializedCloneCallback;
    public function initialize(): void {
        parent::__construct(new DateTimeImmutable('2040-05-06'), new DateInterval('P9D'), 8);
    }
}
foreach ([new UninitializedDateTime, new UninitializedDateTimeImmutable] as $original) {
    echo (clone $original)->format('Y-m-d'), "\n";
}
echo (clone new UninitializedDateTimeZone)->getName(), "\n";
echo (clone new UninitializedDateInterval)->format('%d'), "\n";
$period = clone new UninitializedDatePeriod;
echo $period->getStartDate()->format('Y-m-d'), "\n";
echo $period->getDateInterval()->format('%d'), "\n";
echo $period->getRecurrences(), "\n";
?>
--EXPECT--
UninitializedDateTime callback
2040-05-06
UninitializedDateTimeImmutable callback
2040-05-06
UninitializedDateTimeZone callback
Asia/Tokyo
UninitializedDateInterval callback
9
UninitializedDatePeriod callback
2040-05-06
9
8
