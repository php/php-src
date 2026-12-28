--TEST--
Intl __clone() callbacks can use the copy and release the original object
--EXTENSIONS--
intl
--FILE--
<?php
trait ReleaseOriginal {
    public function __clone() {
        echo static::class, ': ', $this->state(), "\n";
        $GLOBALS['original'] = null;
    }
}
class ReleaseNumberFormatter extends NumberFormatter {
    use ReleaseOriginal;
    public function state(): string { return $this->format(5); }
}
class ReleaseDateFormatter extends IntlDateFormatter {
    use ReleaseOriginal;
    public function state(): string { return $this->format(0); }
}
class ReleaseMessageFormatter extends MessageFormatter {
    use ReleaseOriginal;
    public function state(): string { return $this->format([5]); }
}
class ReleasePatternGenerator extends IntlDatePatternGenerator {
    use ReleaseOriginal;
    public function state(): string { return $this->getBestPattern('y'); }
}
class ReleaseCalendar extends IntlGregorianCalendar {
    use ReleaseOriginal;
    public function state(): string { return (string) $this->get(IntlCalendar::FIELD_YEAR); }
}
class ReleaseSpoofchecker extends Spoofchecker {
    use ReleaseOriginal;
    public function state(): string { return var_export($this->areConfusable('a', 'b'), true); }
}
class ReleaseBreakIterator extends IntlRuleBasedBreakIterator {
    use ReleaseOriginal;
    public function state(): string { return $this->getText() . ' ' . $this->last(); }
}

$create = [
    fn() => new ReleaseNumberFormatter('en_US', NumberFormatter::DECIMAL),
    fn() => new ReleaseDateFormatter('en_US', pattern: 'yyyy-MM-dd', timezone: 'UTC'),
    fn() => new ReleaseMessageFormatter('en_US', '{0,number} files'),
    fn() => new ReleasePatternGenerator('en_US'),
    function () {
        $calendar = new ReleaseCalendar('UTC');
        $calendar->set(IntlCalendar::FIELD_YEAR, 2001);
        return $calendar;
    },
    fn() => new ReleaseSpoofchecker(),
    function () {
        $iterator = new ReleaseBreakIterator('.;');
        $iterator->setText('abc');
        return $iterator;
    },
];
foreach ($create as $function) {
    $original = $function();
    $copy = clone $original;
    var_dump($original);
    echo 'copy: ', $copy->state(), "\n";
}
?>
--EXPECT--
ReleaseNumberFormatter: 5
NULL
copy: 5
ReleaseDateFormatter: 1970-01-01
NULL
copy: 1970-01-01
ReleaseMessageFormatter: 5 files
NULL
copy: 5 files
ReleasePatternGenerator: y
NULL
copy: y
ReleaseCalendar: 2001
NULL
copy: 2001
ReleaseSpoofchecker: false
NULL
copy: false
ReleaseBreakIterator: abc 3
NULL
copy: abc 3
