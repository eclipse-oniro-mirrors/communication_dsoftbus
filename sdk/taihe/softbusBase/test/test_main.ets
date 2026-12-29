import rpc from "@ohos.rpc";
function testMessageSequence() {
    try {
        console.log(`into fun -----------`);
        let data = rpc.MessageSequence.create();
        console.log(`data gen-----------`);
        data.writeInt(123);
        console.log(`writeInt ----------- success`);
        let res = data.readInt();
        console.log(`readInt-----------:`, res);
    } catch(err) {
        console.log(`err-----------:`, err);
    }
}
function main() {
    console.log(`main start-----------`);
    testMessageSequence();
    console.log(`main end-----------`);
}