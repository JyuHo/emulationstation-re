//! What is in what on the screen. C++ makes and deletes the components, so they point to each other: a component
//! leaves its parent before it is freed, and its children forget it.

use es_utils::component_state::State;
use es_utils::widget::Widget;
use std::ffi::c_void;
use std::ptr::null_mut;

/// `EsComponent` of `es_rust.h`: a component and its place among the others.
#[repr(C)]
pub struct Node {
    pub state: State,
    /// The C++ object.
    owner: *mut c_void,
    parent: *mut Node,
    /// What C++ sees of `list`.
    children: *const *mut Node,
    child_count: usize,
    list: Vec<*mut Node>,
    /// If it is written in Rust.
    pub widget: Option<Box<dyn Widget>>,
}

impl Node {
    pub fn new(owner: *mut c_void) -> Self {
        let list = Vec::new();
        Self {
            state: State::default(),
            owner,
            parent: null_mut(),
            children: list.as_ptr(),
            child_count: 0,
            list,
            widget: None,
        }
    }

    /// All the changes of the list are made here, so that C++ sees them.
    fn change<T>(&mut self, change: impl FnOnce(&mut Vec<*mut Node>) -> T) -> T {
        let result = change(&mut self.list);
        self.children = self.list.as_ptr();
        self.child_count = self.list.len();
        result
    }

    /// Only the first one: a child that moves to the end is there twice for a moment.
    fn forget(&mut self, child: *mut Node) {
        self.change(|list| {
            if let Some(index) = list.iter().position(|&item| item == child) {
                list.remove(index);
            }
        });
    }
}

/// Puts the child after the others, and takes it out of where it was.
///
/// # Safety
/// The two components are valid, and so is the parent of the child.
#[no_mangle]
pub unsafe extern "C" fn es_component_add_child(node: *mut Node, child: *mut Node) {
    // SAFETY: guaranteed by the caller
    unsafe { (*node).change(|list| list.push(child)) };
    // SAFETY: guaranteed by the caller
    let old = unsafe { (*child).parent };
    if !old.is_null() {
        // SAFETY: guaranteed by the caller. It can be `node`, that nothing borrows here
        unsafe { (*old).forget(child) };
    }
    // SAFETY: guaranteed by the caller
    unsafe { es_component_set_parent(child, node) };
}

/// `false` if the child is in another component: it is not in this one any more, but stays in the list of the other.
///
/// # Safety
/// The two components are valid.
#[no_mangle]
pub unsafe extern "C" fn es_component_remove_child(node: *mut Node, child: *mut Node) -> bool {
    // SAFETY: guaranteed by the caller
    let parent = unsafe { std::mem::replace(&mut (*child).parent, null_mut()) };
    if parent.is_null() {
        return true;
    }
    // SAFETY: guaranteed by the caller
    unsafe { (*node).forget(child) };
    parent == node
}

/// The child is shown if its parent is. The list of the parent does not change.
///
/// # Safety
/// The child is valid, and so is the parent if there is one.
#[no_mangle]
pub unsafe extern "C" fn es_component_set_parent(child: *mut Node, parent: *mut Node) {
    // SAFETY: guaranteed by the caller
    unsafe { (*child).parent = parent };
    if !parent.is_null() {
        // SAFETY: guaranteed by the caller
        unsafe { (*child).state.is_showing = (*parent).state.is_showing };
    }
}

/// The children still know their parent.
#[no_mangle]
pub extern "C" fn es_component_clear_children(node: &mut Node) {
    node.change(Vec::clear);
}

#[no_mangle]
pub extern "C" fn es_component_has_child(node: &Node, child: *mut Node) -> bool {
    node.list.contains(&child)
}

/// # Safety
/// The component is valid, and so is its parent if it has one.
#[no_mangle]
pub unsafe extern "C" fn es_component_set_z_index(node: *mut Node, index: f32) {
    // SAFETY: guaranteed by the caller
    let parent = unsafe {
        if (*node).state.place.z_index == index {
            return;
        }
        (*node).state.place.z_index = index;
        (*node).parent
    };
    if !parent.is_null() {
        // SAFETY: guaranteed by the caller
        unsafe { (*parent).state.is_to_sort = true };
    }
}

/// The lowest first: the last one is drawn over the others.
///
/// # Safety
/// The component and its children are valid.
#[no_mangle]
pub unsafe extern "C" fn es_component_sort_children(node: *mut Node) {
    // SAFETY: guaranteed by the caller, and a component is not its own child
    let index = |child: &*mut Node| unsafe { (**child).state.place.z_index };
    // SAFETY: guaranteed by the caller
    let node = unsafe { &mut *node };
    // What is not a number goes to an end: without a real order, the sort could stop the program
    node.change(|list| {
        list.sort_by(|a, b| {
            let (a, b) = (index(a), index(b));
            a.partial_cmp(&b).unwrap_or_else(|| a.total_cmp(&b))
        });
    });
}
