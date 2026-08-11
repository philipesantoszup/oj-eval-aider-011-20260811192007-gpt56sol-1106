#ifndef SJTU_PRIORITY_QUEUE_HPP
#define SJTU_PRIORITY_QUEUE_HPP

#include <cstddef>
#include <functional>
#include "exceptions.hpp"

namespace sjtu {

/**
 * @brief A mergeable max-priority queue implemented as a leftist heap.
 *
 * If Compare throws during push, pop, or merge, the involved queue or queues
 * retain their original contents and structure, and sjtu::runtime_error is
 * thrown.
 */
template<typename T, class Compare = std::less<T>>
class priority_queue {
private:
	struct node {
		T value;
		node *left;
		node *right;
		node *parent;
		size_t distance;

		explicit node(const T &value_)
			: value(value_), left(nullptr), right(nullptr),
			  parent(nullptr), distance(1) {}
	};

	Compare *compare_;
	node *root_;
	size_t size_;

	static size_t node_distance(const node *current) {
		return current == nullptr ? 0 : current->distance;
	}

	/**
	 * Merge two leftist heaps.
	 *
	 * All comparator calls occur while descending the recursion. Structural
	 * changes are made only while unwinding, after every comparator call has
	 * succeeded. Consequently, a comparator exception leaves both input heaps
	 * unchanged.
	 */
	node *meld(node *first, node *second) {
		if (first == nullptr) return second;
		if (second == nullptr) return first;

		if ((*compare_)(first->value, second->value)) {
			node *temporary = first;
			first = second;
			second = temporary;
		}

		node *merged_right = meld(first->right, second);
		first->right = merged_right;
		if (first->right != nullptr) {
			first->right->parent = first;
		}

		if (node_distance(first->left) < node_distance(first->right)) {
			node *temporary = first->left;
			first->left = first->right;
			first->right = temporary;
		}

		if (first->left != nullptr) {
			first->left->parent = first;
		}
		if (first->right != nullptr) {
			first->right->parent = first;
		}

		first->distance = node_distance(first->right) + 1;
		return first;
	}

	/**
	 * Destroy a tree without recursion, avoiding stack overflow for a highly
	 * unbalanced left chain.
	 */
	static void clear_tree(node *tree_root) {
		node *current = tree_root;

		while (current != nullptr) {
			if (current->left != nullptr) {
				current = current->left;
			} else if (current->right != nullptr) {
				current = current->right;
			} else {
				node *parent = current->parent;

				if (parent != nullptr) {
					if (parent->left == current) {
						parent->left = nullptr;
					} else {
						parent->right = nullptr;
					}
				}

				delete current;
				current = parent;
			}
		}
	}

	/**
	 * Deep-copy a tree iteratively. Parent links allow traversal without an
	 * auxiliary container or recursive call stack.
	 */
	static node *clone_tree(const node *source_root) {
		if (source_root == nullptr) return nullptr;

		node *copy_root = nullptr;

		try {
			copy_root = new node(source_root->value);
			copy_root->distance = source_root->distance;

			const node *source = source_root;
			const node *previous = nullptr;
			node *destination = copy_root;

			while (source != nullptr) {
				if (previous == source->parent) {
					if (source->left != nullptr) {
						node *new_child = new node(source->left->value);
						new_child->distance = source->left->distance;
						new_child->parent = destination;
						destination->left = new_child;

						previous = source;
						source = source->left;
						destination = new_child;
						continue;
					}

					if (source->right != nullptr) {
						node *new_child = new node(source->right->value);
						new_child->distance = source->right->distance;
						new_child->parent = destination;
						destination->right = new_child;

						previous = source;
						source = source->right;
						destination = new_child;
						continue;
					}
				} else if (previous == source->left) {
					if (source->right != nullptr) {
						node *new_child = new node(source->right->value);
						new_child->distance = source->right->distance;
						new_child->parent = destination;
						destination->right = new_child;

						previous = source;
						source = source->right;
						destination = new_child;
						continue;
					}
				}

				previous = source;
				source = source->parent;
				destination = destination->parent;
			}
		} catch (...) {
			clear_tree(copy_root);
			throw;
		}

		return copy_root;
	}

	void swap_with(priority_queue &other) {
		Compare *temporary_compare = compare_;
		compare_ = other.compare_;
		other.compare_ = temporary_compare;

		node *temporary_root = root_;
		root_ = other.root_;
		other.root_ = temporary_root;

		size_t temporary_size = size_;
		size_ = other.size_;
		other.size_ = temporary_size;
	}

public:
	/**
	 * @brief Default constructor.
	 */
	priority_queue()
		: compare_(new Compare()), root_(nullptr), size_(0) {}

	/**
	 * @brief Copy constructor.
	 * @param other The priority_queue to be copied.
	 */
	priority_queue(const priority_queue &other)
		: compare_(nullptr), root_(nullptr), size_(0) {
		try {
			compare_ = new Compare(*other.compare_);
			root_ = clone_tree(other.root_);
			size_ = other.size_;
		} catch (...) {
			clear_tree(root_);
			delete compare_;
			throw;
		}
	}

	/**
	 * @brief Destructor.
	 */
	~priority_queue() {
		clear_tree(root_);
		delete compare_;
	}

	/**
	 * @brief Assignment operator.
	 * @param other The priority_queue to be assigned from.
	 * @return A reference to this priority_queue after assignment.
	 */
	priority_queue &operator=(const priority_queue &other) {
		if (this == &other) return *this;

		priority_queue temporary(other);
		swap_with(temporary);
		return *this;
	}

	/**
	 * @brief Get the top element of the priority queue.
	 * @return A const reference to the top element.
	 * @throws container_is_empty if the queue is empty.
	 */
	const T &top() const {
		if (root_ == nullptr) {
			throw container_is_empty();
		}
		return root_->value;
	}

	/**
	 * @brief Push a new element into the priority queue.
	 * @param element The element to be pushed.
	 */
	void push(const T &element) {
		node *new_node = new node(element);

		try {
			node *new_root = meld(root_, new_node);
			new_root->parent = nullptr;
			root_ = new_root;
			++size_;
		} catch (...) {
			delete new_node;
			throw runtime_error();
		}
	}

	/**
	 * @brief Delete the top element from the priority queue.
	 * @throws container_is_empty if the queue is empty.
	 */
	void pop() {
		if (root_ == nullptr) {
			throw container_is_empty();
		}

		node *old_root = root_;
		node *new_root = nullptr;

		try {
			new_root = meld(old_root->left, old_root->right);
		} catch (...) {
			throw runtime_error();
		}

		if (new_root != nullptr) {
			new_root->parent = nullptr;
		}

		root_ = new_root;
		--size_;
		delete old_root;
	}

	/**
	 * @brief Return the number of elements in the priority queue.
	 * @return The number of elements.
	 */
	size_t size() const {
		return size_;
	}

	/**
	 * @brief Check whether the container is empty.
	 * @return true if empty, otherwise false.
	 */
	bool empty() const {
		return size_ == 0;
	}

	/**
	 * @brief Merge another priority_queue into this one.
	 *
	 * On success, other is empty. Self-merge is treated as a no-op.
	 * The merge has O(log(n + m)) complexity.
	 *
	 * @param other The priority_queue to be merged.
	 */
	void merge(priority_queue &other) {
		if (this == &other || other.root_ == nullptr) {
			return;
		}

		node *new_root = nullptr;

		try {
			new_root = meld(root_, other.root_);
		} catch (...) {
			throw runtime_error();
		}

		if (new_root != nullptr) {
			new_root->parent = nullptr;
		}

		root_ = new_root;
		size_ += other.size_;
		other.root_ = nullptr;
		other.size_ = 0;
	}
};

}

#endif
