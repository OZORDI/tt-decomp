/**
 * at_range_array.hpp — array with a fixed number of elements
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

template <class Element, int Count> class atRangeArray {
public:
    Element& operator[](int index) { return m_elements[index]; }
    const Element& operator[](int index) const { return m_elements[index]; }

    Element* begin() { return m_elements; }
    const Element* begin() const { return m_elements; }
    Element* end() { return m_elements + Count; }
    const Element* end() const { return m_elements + Count; }

private:
    Element m_elements[Count];
};
