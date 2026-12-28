--TEST--
Date clone callbacks can read and change the copied native state
--INI--
date.timezone=UTC
--FILE--
<?php
trait CloneCallback {
    public string $marker = 'original';
    public function __clone() {
        echo 'callback: ', $this->state(), "\n";
        $this->change();
        $this->marker = 'clone';
    }
}
class CloneDateTime extends DateTime {
    use CloneCallback;
    public function state(): string { return $this->format('Y-m-d'); }
    public function change(): void { $this->modify('+1 day'); }
}
class CloneDateTimeImmutable extends DateTimeImmutable {
    use CloneCallback;
    public function state(): string { return $this->format('Y-m-d'); }
    public function change(): void { parent::__construct('2040-05-06'); }
}
class CloneDateTimeZone extends DateTimeZone {
    use CloneCallback;
    public function state(): string { return $this->getName(); }
    public function change(): void { parent::__construct('Asia/Tokyo'); }
}
class CloneDateInterval extends DateInterval {
    use CloneCallback;
    public function state(): string { return $this->format('%d'); }
    public function change(): void { $this->d = 9; }
}
class CloneDatePeriod extends DatePeriod {
    use CloneCallback;
    public function state(): string { return $this->getStartDate()->format('Y-m-d'); }
    public function change(): void {
        parent::__construct(new DateTimeImmutable('2040-05-06'), new DateInterval('P9D'), 8);
    }
}
$objects = [
    new CloneDateTime('2001-02-03'),
    new CloneDateTimeImmutable('2001-02-03'),
    new CloneDateTimeZone('Europe/Paris'),
    new CloneDateInterval('P2D'),
    new CloneDatePeriod(new DateTimeImmutable('2001-02-03'), new DateInterval('P2D'), 2),
];
foreach ($objects as $original) {
    $copy = clone $original;
    echo 'original: ', $original->state(), ' ', $original->marker, "\n";
    echo 'clone: ', $copy->state(), ' ', $copy->marker, "\n";
}
?>
--EXPECT--
callback: 2001-02-03
original: 2001-02-03 original
clone: 2001-02-04 clone
callback: 2001-02-03
original: 2001-02-03 original
clone: 2040-05-06 clone
callback: Europe/Paris
original: Europe/Paris original
clone: Asia/Tokyo clone
callback: 2
original: 2 original
clone: 9 clone
callback: 2001-02-03
original: 2001-02-03 original
clone: 2040-05-06 clone
