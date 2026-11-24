#include "stdafx.h"
#include "../Minecraft.World/net.minecraft.world.level.tile.entity.h"
#include "../Minecraft.World/Facing.h"
#include "ModelPart.h"
#include "ShulkerModel.h"
#include "ShulkerBoxRenderer.h"
#include "Minecraft.h"
#include "Common/Colours/ColourTable.h"

ResourceLocation ShulkerBoxRenderer::SHULKER_BOX_LOCATION = ResourceLocation(TN_MOB_SHULKER);

static const int SHULKER_BOX_COLOR_RGB[16] =
{
	0xFFFFFF, 0xFF760B, 0xC341B6, 0x31A9E2, 0xFFC02B, 0x74C218, 0xF589A9, 0x4B4F52,
	0x999991, 0x22919C, 0x9B6E9B, 0x3537A4, 0x7C4C29, 0x5F7928, 0xA81513, 0x2A2A2F
};

ShulkerBoxRenderer::ShulkerBoxRenderer()
{
	model = new ShulkerModel();
}

ShulkerBoxRenderer::~ShulkerBoxRenderer()
{
	delete model;
}

void ShulkerBoxRenderer::renderParts(float progress, bool useCompiled)
{
	model->base->render(1.0f / 16.0f, useCompiled);
	glPushMatrix();
	glTranslatef(0.0f, -progress * ShulkerBoxTileEntity::LID_HEIGHT_FACTOR, 0.0f);
	glRotatef(ShulkerBoxTileEntity::LID_ROTATION_DEGREES * progress, 0.0f, 1.0f, 0.0f);
	model->lid->render(1.0f / 16.0f, useCompiled);
	glPopMatrix();
}

void ShulkerBoxRenderer::render(shared_ptr<TileEntity> tileEntity, double x, double y, double z, float a, bool setColor, float alpha, bool useCompiled)
{
	shared_ptr<ShulkerBoxTileEntity> box = dynamic_pointer_cast<ShulkerBoxTileEntity>(tileEntity);
	if (box == nullptr) return;

	int facing = Facing::UP;
	if (box->hasLevel())
	{
		facing = box->getData() % 6;
	}

	int color = box->getColor() & 15;
	unsigned int rgb = 0;
	ColourTable *table = Minecraft::GetInstance()->getColourTable();
	if (table != nullptr)
	{
		rgb = table->getColour(static_cast<eMinecraftColour>(eMinecraftColour_Shulker_Box_White + color)) & 0xFFFFFF;
	}
	if (rgb == 0) rgb = SHULKER_BOX_COLOR_RGB[color];

	model->lid->setPos(0.0f, 24.0f, 0.0f);
	model->lid->xRot = 0.0f;
	model->lid->yRot = 0.0f;

	float progress = box->getProgress(a);

	bindTexture(&SHULKER_BOX_LOCATION);
	glPushMatrix();
	glEnable(GL_RESCALE_NORMAL);
	glDisable(GL_CULL_FACE);
	glTranslatef(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 1.5f, static_cast<float>(z) + 0.5f);
	glScalef(1.0f, -1.0f, -1.0f);
	glTranslatef(0.0f, 1.0f, 0.0f);
	glScalef(0.9995f, 0.9995f, 0.9995f);
	glTranslatef(0.0f, -1.0f, 0.0f);

	switch (facing)
	{
	case Facing::DOWN:
		glTranslatef(0.0f, 2.0f, 0.0f);
		glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
		break;
	case Facing::NORTH:
		glTranslatef(0.0f, 1.0f, 1.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
		break;
	case Facing::SOUTH:
		glTranslatef(0.0f, 1.0f, -1.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		break;
	case Facing::WEST:
		glTranslatef(-1.0f, 1.0f, 0.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
		break;
	case Facing::EAST:
		glTranslatef(1.0f, 1.0f, 0.0f);
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
		break;
	default:
		break;
	}

	if (setColor)
	{
		glColor4f(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, alpha);
	}
	renderParts(progress, useCompiled);

	if (setColor)
	{
		glColor4f(1.0f, 1.0f, 1.0f, alpha);
	}
	glMatrixMode(GL_TEXTURE);
	glLoadIdentity();
	glTranslatef(0.0f, 0.5f, 0.0f);
	glMatrixMode(GL_MODELVIEW);
	renderParts(progress, useCompiled);
	glMatrixMode(GL_TEXTURE);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);

	glEnable(GL_CULL_FACE);
	glDisable(GL_RESCALE_NORMAL);
	glPopMatrix();
	if (setColor) glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}
