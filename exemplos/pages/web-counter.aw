// AssisWeb: the click counter of web-counter.assis, written as a script.
// Code at the top runs when the page loads; there is no fn main.
//   assis build exemplos/pages/web-counter.aw -o web-counter.asv3
state.setInt("count", 0);
showCount();

function increment(event) {
    state.setInt("count", state.getInt("count") + 1);
    showCount();
}

function reset(event) {
    state.setInt("count", 0);
    console.log("counter reset");
    showCount();
    // The status line is optional: findById returns None when it is missing.
    match (document.findById("status")) {
        Some(status) { status.setText("Counter was reset."); }
        None { console.warn("no status line"); }
    }
}

function showCount() {
    const count = state.getInt("count");
    document.requireById("count").setNumber(count);
    // Text built at run time lasts until this event ends.
    document.requireById("summary").setTextFrom(makeText().add("Clicked ").addNumber(count).add(" times"));
}
