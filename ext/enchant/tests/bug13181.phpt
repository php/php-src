--TEST--
bug #13181, leaving a context frees the broker resources
--EXTENSIONS--
enchant
--SKIPIF--
<?php
$broker = enchant_broker_init();

if (!$broker) {
    echo "skip: Unable to init broker\n";
    exit;
}

if (!enchant_broker_list_dicts($broker)) {
    @enchant_broker_free($broker);

    echo "skip: No broker dicts installed\n";
}

@enchant_broker_free($broker);
?>
--FILE--
<?php
function get_dictionary() {
    $rBroker = enchant_broker_init();
    $dicts = enchant_broker_list_dicts($rBroker);
    $t = enchant_broker_request_dict($rBroker, $dicts[0]['lang_tag']);
    var_dump($t);
    return $t;
}
$rDict = get_dictionary();
var_dump($rDict);
enchant_dict_suggest($rDict, "soong");

function get_broker() {
    $t = enchant_broker_init();
    var_dump($t);
    return $t;
}

$rbroker = get_broker();
var_dump($rbroker);

function get_dict($broker) {
    $dicts = enchant_broker_list_dicts($broker);
    $t = enchant_broker_request_dict($broker, $dicts[0]['lang_tag']);
    var_dump($t);
    return $t;
}
$rDict = get_dict($rbroker);
var_dump($rDict);
?>
--EXPECTF--
object(EnchantDictionary)#%d (0) {
}
object(EnchantDictionary)#%d (0) {
}
object(EnchantBroker)#%d (0) {
}
object(EnchantBroker)#%d (0) {
}
object(EnchantDictionary)#%d (0) {
}
object(EnchantDictionary)#%d (0) {
}

