#include "types.hpp"
#include "util.hpp"

#include <iostream>

namespace wad {

    void Header::print() {
        std::cout << "======================== WAD HEADER ========================\n";
        std::cout << "Identification: " << m_identification << "\n";
        std::cout << "Num Lumps: " << m_numLumps << "\n";
        std::cout << "Directory Offset: " << m_directoryOffset << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void LumpEntry::print() {
        std::cout << "======================== LUMP ENTRY ========================\n";
        std::cout << "Name: " << m_name << "\n";
        std::cout << "File Offset: " << m_pos << "\n";
        std::cout << "Size: " << m_size << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Thing::print() {
        std::cout << "======================== THING ========================\n";
        std::cout << "X Position: " << m_xPosition << "\n";
        std::cout << "Y Position: " << m_yPosition << "\n";
        std::cout << "Angle: " << m_angle << "\n";
        std::cout << "Type: " << m_type << "\n";
        std::cout << "Flags: " << m_flags << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Linedef::print() {
        std::cout << "======================== LINEDEF ========================\n";
        std::cout << "Start Vertex: " << m_startVertex << "\n";
        std::cout << "End Vertex: " << m_endVertex << "\n";
        std::cout << "Flags: " << m_flags << "\n";
        std::cout << "Type: " << m_type << "\n";
        std::cout << "Sector Tag: " << m_sectorTag << "\n";
        std::cout << "Front Sidedef: " << m_frontSidedef << "\n";
        std::cout << "Back Sidedef: " << m_backSidedef << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Sidedef::print() {
        std::cout << "======================== SIDEDEF ========================\n";
        std::cout << "X Offset: " << m_xOffset << "\n";
        std::cout << "Y Offset: " << m_yOffset << "\n";
        std::cout << "Upper Texture Name: " << m_upperTextureName << "\n";
        std::cout << "Lower Texture Name: " << m_lowerTextureName << "\n";
        std::cout << "Middle Texture Name: " << m_middleTextureName << "\n";
        std::cout << "Sector Number: " << m_sectorNumber << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Vertex::print() {
        std::cout << "======================== VERTEX ========================\n";
        std::cout << "X Position: " << m_xPosition << "\n";
        std::cout << "Y Position: " << m_yPosition << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Seg::print() {
        std::cout << "======================== SEG ========================\n";
        std::cout << "Start Vertex: " << m_startVertex << "\n";
        std::cout << "End Vertex: " << m_endVertex << "\n";
        std::cout << "Angle: " << m_angle << "\n";
        std::cout << "Linedef: " << m_linedef << "\n";
        std::cout << "Direction: " << m_direction << "\n";
        std::cout << "Offset: " << m_offset << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Subsector::print() {
        std::cout << "======================== SUBSECTOR ========================\n";
        std::cout << "Num Seg: " << m_numSeg << "\n";
        std::cout << "First Seg: " << m_firstSeg << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Node::print() {
        std::cout << "======================== NODE ========================\n";
        std::cout << "X Partition Start: " << m_xPartitionStart << "\n";
        std::cout << "Y Partition Start: " << m_yPartitionStart << "\n";
        std::cout << "X Partition Change: " << m_xPartitionChange << "\n";
        std::cout << "Y Partition Change: " << m_yPartitionChange << "\n";

        std::cout << "Right Box: ";
        for(int i = 0; i < 4; i++)
            std::cout << m_bbox[0][i] << " ";
        std::cout << "\n";

        std::cout << "Left Box: ";
        for(int i = 0; i < 4; i++)
            std::cout << m_bbox[1][i] << " ";
        std::cout << "\n";
        
        std::cout << "Right Child: " << m_children[0] << "\n";
        std::cout << "Left Child: " << m_children[1] << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Sector::print() {
        std::cout << "======================== SECTOR ========================\n";
        std::cout << "Floor Height: " << m_floorHeight << "\n";
        std::cout << "Ceiling Height: " << m_ceilingHeight << "\n";
        std::cout << "Floor Texture Name: " << m_floorTextureName << "\n";
        std::cout << "Ceiling Texture Name: " << m_ceilingTextureName << "\n";
        std::cout << "Light Level: " << m_lightLevel << "\n";
        std::cout << "Special: " << m_special << "\n";
        std::cout << "Tag: " << m_tag << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Color::print() {
        std::cout << "======================== COLOR ========================\n";
        std::cout << "Red: " << m_red << "\n";
        std::cout << "Green: " << m_green << "\n";
        std::cout << "Blue: " << m_blue << "\n";
        std::cout << "============================================================\n\n\n";
    }

    void Playpal::print() {
        std::cout << "======================== PLAYPAL ========================\n";
        for(int i = 0; i < 256; i++) {
            std::cout << (uint32_t)m_color[i].m_red << " " << (uint32_t)m_color[i].m_green << " " << (uint32_t)m_color[i].m_blue << " | ";
        }
        std::cout << "\n============================================================\n\n\n";
    }

    void Post::print() {
        std::cout << "{ topDelta: " << (uint32_t)m_topDelta << ", length: " << m_paletteIndices.size() << " } ";
    }

    void Patch::print() {
        std::cout << "======================== PATCH ========================\n";
        std::cout << "Width: " << m_width << "\n";
        std::cout << "Height: " << m_height << "\n";
        std::cout << "Left Offset: " << m_leftOffset << "\n";
        std::cout << "Top Offset: " << m_topOffset << "\n";
        std::cout << "Post Count: " << m_posts.size() << "\n";
        std::cout << "============================================================\n\n\n";
    }

}