#include "port/gameplay/people_social.h"
#include "port/gameplay/people_walk.h"

#include "field_sprite.h"
#include "map_object.h"

// A short, wordless reply in the field. Bottom to top, one bit per pixel.
static const u8 sMarks[][7] = {
    [SOCIAL_QUESTION] = { 0x08, 0, 0x08, 0x0C, 0x02, 0x22, 0x1C },
    [SOCIAL_NOTE] = { 0x70, 0x78, 0x78, 0x18, 0x18, 0x1F, 0x1F },
    [SOCIAL_SMILE] = { 0, 0x1C, 0x22, 0, 0x22, 0x22, 0 },
};

// Leave room for the face of someone standing immediately behind the speaker.
static int BubbleSide(FieldSystem *field, MapObject *speaker)
{
    int x = MapObject_GetX(speaker), z = MapObject_GetZ(speaker);
    if (!PeopleWalk_IsTaken(field, speaker, x, z - 1) && !PeopleWalk_IsTaken(field, speaker, x, z - 2)) {
        return 0;
    }
    return PeopleWalk_IsTaken(field, speaker, x + 1, z - 1) ? -1 : 1;
}

static void Bubble(const SpriteView *view, Vec3 pos, int symbol, int side)
{
    pos.x += view->right.x * 15 * side;
    pos.z += view->right.z * 15 * side;
    pos.y += side ? -6 : 4;
    static const int edge[] = { 4, 6, 7, 7, 7, 7, 7, 7, 7, 6, 4 };
    GXRgb ink = GX_RGB(5, 6, 10), paper = GX_RGB(31, 31, 29);
    for (int y = 0; y < 11; y++) {
        int half = edge[y];
        G3_Color(ink);
        FacingRun(view, pos, -half, 25 + y, half * 2, 1);
        if (y && y != 10) {
            G3_Color(paper);
            FacingRun(view, pos, 1 - half, 25 + y, half * 2 - 2, 2);
        }
    }
    for (int i = 0; i < 3; i++) {
        int tip = -(i + 3) * side;
        G3_Color(ink);
        FacingRun(view, pos, tip - 3 + i, 25 - i, 6 - 2 * i, 1);
        if (i < 2) {
            G3_Color(paper);
            FacingRun(view, pos, tip - 2 + i, 25 - i, 4 - 2 * i, 2);
        }
    }
    G3_Color(symbol == SOCIAL_NOTE ? GX_RGB(19, 5, 19) : symbol == SOCIAL_SMILE ? GX_RGB(25, 6, 7)
                                                                                : ink);
    if (symbol == SOCIAL_DOTS) {
        for (int x = -5; x <= 3; x += 4) {
            FacingRun(view, pos, x, 29, 2, 3);
            FacingRun(view, pos, x, 30, 2, 3);
        }
        return;
    }
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 7; x++) {
            if (sMarks[symbol][y] & (0x40 >> x)) {
                FacingRun(view, pos, x - 3.5f, 27 + y, 1, 3);
            }
        }
    }
}

void PeopleSocial_Draw(FieldSystem *field)
{
    if (!field->mapObjMan) {
        return;
    }
    SpriteView view;
    BOOL started = FALSE;
    MapObject *object;
    int index = 0;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        const SocialPose *pose = PeopleSocial_Get(object);
        if (!pose || !pose->symbol || MapObject_IsHidden(object)) {
            continue;
        }
        const VecFx32 *p = MapObject_GetPos(object);
        Vec3 pos = { p->x / (float)FX32_ONE, (p->y + pose->lift) / (float)FX32_ONE, p->z / (float)FX32_ONE + 6 };
        if (!PointVisible(field, pos)) {
            continue;
        }
        if (!started) {
            view = BeginSpriteView(field);
            BeginSprite();
            started = TRUE;
        }
        if (InReach(&view, pos)) {
            Bubble(&view, pos, pose->symbol, BubbleSide(field, object));
        }
    }
    if (started) {
        G3_End();
        EndWorldParticles();
    }
}
