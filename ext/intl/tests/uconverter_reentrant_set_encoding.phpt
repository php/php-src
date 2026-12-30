--TEST--
UConverter rejects re-entrant encoding changes and reinitialization during convert()
--EXTENSIONS--
intl
--FILE--
<?php
class MutatingConverter extends UConverter {
    public bool $throwInCallback = false;

    public function toUCallback($reason, $source, $codeUnits, &$error): string|int|array|null {
        if ($reason === UConverter::REASON_ILLEGAL) {
            if ($this->throwInCallback) {
                throw new RuntimeException('boom');
            }
            var_dump($this->setSourceEncoding('latin1'));
            var_dump($this->setDestinationEncoding('latin1'));
            $this->__construct('latin1', 'latin1');
            var_dump($this->getErrorMessage());
        }
        return parent::toUCallback($reason, $source, $codeUnits, $error);
    }

    public function fromUCallback($reason, $source, $codePoint, &$error): string|int|array|null {
        if ($reason === UConverter::REASON_UNASSIGNED) {
            var_dump($this->setSourceEncoding('latin1'));
            var_dump($this->setDestinationEncoding('latin1'));
            $this->__construct('latin1', 'latin1');
            var_dump($this->getErrorMessage());
        }
        return parent::fromUCallback($reason, $source, $codePoint, $error);
    }
}

echo "--- toUCallback ---\n";
$c = new MutatingConverter('utf-8', 'ascii');
var_dump(bin2hex($c->convert("a\xFFb")));
var_dump($c->setSourceEncoding('latin1'));
var_dump($c->setDestinationEncoding('latin1'));

echo "--- fromUCallback ---\n";
$c2 = new MutatingConverter('ascii', 'utf-8');
var_dump(bin2hex($c2->convert("a\xC3\xA9b")));
var_dump($c2->setSourceEncoding('latin1'));
var_dump($c2->setDestinationEncoding('latin1'));

echo "--- exception unwind ---\n";
$c3 = new MutatingConverter('utf-8', 'ascii');
$c3->throwInCallback = true;
try {
    $c3->convert("a\xFFb");
} catch (RuntimeException $e) {
    echo "caught: " . $e->getMessage() . "\n";
}
var_dump($c3->setSourceEncoding('latin1'));
var_dump($c3->setDestinationEncoding('latin1'));
?>
--EXPECT--
--- toUCallback ---
bool(false)
bool(false)
string(111) "UConverter::__construct(): Cannot reinitialize converter while conversion is in progress: U_INVALID_STATE_ERROR"
bool(false)
bool(false)
string(111) "UConverter::__construct(): Cannot reinitialize converter while conversion is in progress: U_INVALID_STATE_ERROR"
string(6) "611a62"
bool(true)
bool(true)
--- fromUCallback ---
bool(false)
bool(false)
string(111) "UConverter::__construct(): Cannot reinitialize converter while conversion is in progress: U_INVALID_STATE_ERROR"
bool(false)
bool(false)
string(111) "UConverter::__construct(): Cannot reinitialize converter while conversion is in progress: U_INVALID_STATE_ERROR"
string(10) "61efbfbd62"
bool(true)
bool(true)
--- exception unwind ---
caught: boom
bool(true)
bool(true)
